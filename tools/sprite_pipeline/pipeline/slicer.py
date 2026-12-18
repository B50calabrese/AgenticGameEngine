"""Sprite-sheet slicing (auto/islands/grid/single), normalization, and preview annotation."""

from __future__ import annotations

from collections import deque
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from PIL import Image, ImageDraw, ImageFilter

from .image_ops import fit_frame_nearest, remove_background, write_onion_skin_sheet


Box = Tuple[int, int, int, int]  # (x0, y0, x1_excl, y1_excl)


def _foreground_mask(img: Image.Image, alpha_cutoff: int) -> Image.Image:
    alpha = img.getchannel("A")
    return alpha.point(lambda v: 255 if v > alpha_cutoff else 0)


def detect_islands(
    img: Image.Image,
    alpha_cutoff: int = 16,
    merge_gap_px: int = 0,
) -> List[List[Box]]:
    """Finds connected components in an irregular sprite sheet and clusters them into rows."""
    w, h = img.size
    fg_mask = _foreground_mask(img, alpha_cutoff)
    if merge_gap_px > 0:
        grouped = fg_mask.filter(ImageFilter.MaxFilter(size=2 * merge_gap_px + 1))
    else:
        grouped = fg_mask

    fg_px = fg_mask.load()
    grp_px = grouped.load()
    visited = bytearray(w * h)
    raw_boxes: List[Box] = []

    for y in range(h):
        for x in range(w):
            idx = y * w + x
            if visited[idx] or grp_px[x, y] == 0:
                continue
            queue: deque[Tuple[int, int]] = deque([(x, y)])
            visited[idx] = 1
            x0, y0, x1, y1 = w, h, 0, 0
            fg_count = 0

            while queue:
                cx, cy = queue.popleft()
                if fg_px[cx, cy] > 0:
                    fg_count += 1
                    x0 = min(x0, cx)
                    y0 = min(y0, cy)
                    x1 = max(x1, cx + 1)
                    y1 = max(y1, cy + 1)

                for dy in (-1, 0, 1):
                    ny = cy + dy
                    if not (0 <= ny < h):
                        continue
                    for dx in (-1, 0, 1):
                        if dx == 0 and dy == 0:
                            continue
                        nx = cx + dx
                        if 0 <= nx < w:
                            nidx = ny * w + nx
                            if not visited[nidx] and grp_px[nx, ny] > 0:
                                visited[nidx] = 1
                                queue.append((nx, ny))

            if fg_count > 0 and x1 > x0 and y1 > y0:
                raw_boxes.append((x0, y0, x1, y1))

    if not raw_boxes:
        return []

    heights = sorted(b[3] - b[1] for b in raw_boxes)
    median_h = heights[len(heights) // 2]
    row_thresh = max(4.0, median_h * 0.55)

    # Sort by Y center and group into rows
    sorted_by_y = sorted(raw_boxes, key=lambda b: (b[1] + b[3]) * 0.5)
    rows: List[List[Box]] = []
    row_centroids: List[float] = []

    for box in sorted_by_y:
        cy = (box[1] + box[3]) * 0.5
        if not rows or abs(cy - row_centroids[-1]) > row_thresh:
            rows.append([box])
            row_centroids.append(cy)
        else:
            rows[-1].append(box)
            row_centroids[-1] = sum((b[1] + b[3]) * 0.5 for b in rows[-1]) / len(rows[-1])

    for r in rows:
        r.sort(key=lambda b: b[0])
    return rows


def _find_blank_runs(profile: List[bool], min_len: int = 1) -> List[Tuple[int, int]]:
    runs: List[Tuple[int, int]] = []
    start: Optional[int] = None
    for idx, has_fg in enumerate(profile):
        if has_fg and start is None:
            start = idx
        elif not has_fg and start is not None:
            if idx - start >= min_len:
                runs.append((start, idx))
            start = None
    if start is not None and len(profile) - start >= min_len:
        runs.append((start, len(profile)))
    return runs


def detect_grid_cells(
    img: Image.Image,
    rig_cfg: Dict[str, Any],
    cols: Optional[int] = None,
    rows: Optional[int] = None,
    margin: Optional[int] = None,
    gutter: Optional[int] = None,
    alpha_cutoff: int = 16,
) -> List[List[Optional[Box]]]:
    """Slices a grid-based sheet (with optional margin/gutter or auto-gutter) and trims each cell."""
    w, h = img.size
    fg_mask = _foreground_mask(img, alpha_cutoff)
    fg_px = fg_mask.load()

    if margin is None and gutter is None and (cols is None or rows is None):
        # Try auto-gutter band detection across Y then X
        row_has_fg = [any(fg_px[x, y] > 0 for x in range(w)) for y in range(h)]
        col_has_fg = [any(fg_px[x, y] > 0 for y in range(h)) for x in range(w)]
        y_bands = _find_blank_runs(row_has_fg)
        x_bands = _find_blank_runs(col_has_fg)
        expected_cols = int(rig_cfg.get("sheet_cols", 1))
        expected_rows = len(rig_cfg.get("directions", ["default"]))
        if cols is None and h % int(rig_cfg["frame_size_px"][1]) == 0 and w % int(rig_cfg["frame_size_px"][0]) == 0:
            cols = w // int(rig_cfg["frame_size_px"][0])
            rows = h // int(rig_cfg["frame_size_px"][1])
        elif len(x_bands) == expected_cols and len(y_bands) == expected_rows:
            out_bands: List[List[Optional[Box]]] = []
            for y0, y1 in y_bands:
                row_boxes: List[Optional[Box]] = []
                for x0, x1 in x_bands:
                    sub = fg_mask.crop((x0, y0, x1, y1)).getbbox()
                    if sub is None:
                        row_boxes.append(None)
                    else:
                        row_boxes.append((x0 + sub[0], y0 + sub[1], x0 + sub[2], y0 + sub[3]))
                out_bands.append(row_boxes)
            return out_bands

    use_margin = margin if margin is not None else 0
    use_gutter = gutter if gutter is not None else 0
    use_cols = cols if cols is not None else int(rig_cfg.get("sheet_cols", 1))
    use_rows = rows if rows is not None else len(rig_cfg.get("directions", ["default"]))

    avail_w = w - 2 * use_margin - max(0, use_cols - 1) * use_gutter
    avail_h = h - 2 * use_margin - max(0, use_rows - 1) * use_gutter
    step_x = avail_w / max(1, use_cols)
    step_y = avail_h / max(1, use_rows)

    grid: List[List[Optional[Box]]] = []
    for r in range(use_rows):
        row_boxes: List[Optional[Box]] = []
        y0 = int(round(use_margin + r * (step_y + use_gutter)))
        y1 = int(round(y0 + step_y))
        for c in range(use_cols):
            x0 = int(round(use_margin + c * (step_x + use_gutter)))
            x1 = int(round(x0 + step_x))
            cx0, cy0 = max(0, x0), max(0, y0)
            cx1, cy1 = min(w, x1), min(h, y1)
            if cx1 <= cx0 or cy1 <= cy0:
                row_boxes.append(None)
                continue
            sub = fg_mask.crop((cx0, cy0, cx1, cy1)).getbbox()
            if sub is None:
                row_boxes.append(None)
            else:
                row_boxes.append((cx0 + sub[0], cy0 + sub[1], cx0 + sub[2], cy0 + sub[3]))
        grid.append(row_boxes)
    return grid


def choose_auto_mode(
    img: Image.Image,
    rig_cfg: Dict[str, Any],
    alpha_cutoff: int = 16,
) -> Tuple[str, str]:
    w, h = img.size
    cell_w, cell_h = int(rig_cfg["frame_size_px"][0]), int(rig_cfg["frame_size_px"][1])
    expected_rows = len(rig_cfg.get("directions", ["default"]))
    expected_cols = int(rig_cfg.get("sheet_cols", 1))

    if w % cell_w == 0 and h % cell_h == 0:
        if (w // cell_w) == expected_cols and (h // cell_h) == expected_rows:
            return "grid", "dimensions match exact sheet_cols x directions * frame_size_px"

    fg_mask = _foreground_mask(img, alpha_cutoff)
    fg_px = fg_mask.load()
    row_has_fg = [any(fg_px[x, y] > 0 for x in range(w)) for y in range(h)]
    col_has_fg = [any(fg_px[x, y] > 0 for y in range(h)) for x in range(w)]
    y_bands = _find_blank_runs(row_has_fg)
    x_bands = _find_blank_runs(col_has_fg)
    if len(y_bands) == expected_rows and len(x_bands) == expected_cols:
        return "grid", f"detected uniform {expected_cols}x{expected_rows} blank gutters"

    return "islands", "scattered/irregular layout without uniform grid gutters"


def _place_trimmed_in_cell(
    cropped: Image.Image,
    cell_w: int,
    cell_h: int,
    foot_pivot: Tuple[int, int],
    fit_mode: str,
) -> Tuple[Image.Image, bool]:
    fitted, clipped = fit_frame_nearest(cropped, cell_w, cell_h, fit_mode)
    fw, fh = fitted.size
    cell = Image.new("RGBA", (cell_w, cell_h), (0, 0, 0, 0))

    # Align sprite bottom-center onto foot_pivot
    paste_x = foot_pivot[0] - (fw // 2)
    paste_y = foot_pivot[1] - fh
    cell.alpha_composite(fitted, (paste_x, paste_y))
    return cell, clipped


def normalize_sheet(
    raw_path: Path,
    rig_cfg: Dict[str, Any],
    out_path: Path,
    mode: str = "auto",
    remove_bg_mode: str = "none",
    bg_tolerance: int = 12,
    alpha_cutoff: int = 16,
    merge_gap_px: int = 0,
    cols: Optional[int] = None,
    rows: Optional[int] = None,
    margin: Optional[int] = None,
    gutter: Optional[int] = None,
    fit_mode: str = "none",
    verify_out: Optional[Path] = None,
    out_meta: Optional[Path] = None,
) -> Dict[str, Any]:
    raw = Image.open(raw_path).convert("RGBA")
    cleaned, detected_bg = remove_background(raw, remove_bg_mode, bg_tolerance, alpha_cutoff)

    resolved_mode = mode
    mode_reason = "explicit"
    if mode == "auto":
        resolved_mode, mode_reason = choose_auto_mode(cleaned, rig_cfg, alpha_cutoff)

    if resolved_mode == "grid":
        grid_boxes = detect_grid_cells(
            cleaned, rig_cfg, cols=cols, rows=rows, margin=margin, gutter=gutter, alpha_cutoff=alpha_cutoff
        )
    elif resolved_mode == "islands":
        island_rows = detect_islands(cleaned, alpha_cutoff=alpha_cutoff, merge_gap_px=merge_gap_px)
        grid_boxes = [[box for box in r] for r in island_rows]
    else:
        raise ValueError(f"normalize_sheet does not support mode '{resolved_mode}'")

    cell_w, cell_h = int(rig_cfg["frame_size_px"][0]), int(rig_cfg["frame_size_px"][1])
    foot_x, foot_y = int(rig_cfg["foot_pivot_px"][0]), int(rig_cfg["foot_pivot_px"][1])
    target_cols = int(rig_cfg.get("sheet_cols", 1))
    target_rows = len(rig_cfg.get("directions", ["default"]))

    norm_img = Image.new("RGBA", (target_cols * cell_w, target_rows * cell_h), (0, 0, 0, 0))
    onion_cells: List[List[Image.Image]] = []
    warnings: List[str] = []
    clipped_frames = 0
    total_frames = 0

    for r_idx in range(target_rows):
        row_cells: List[Image.Image] = []
        src_row = grid_boxes[r_idx] if r_idx < len(grid_boxes) else []
        for c_idx in range(target_cols):
            box = src_row[c_idx] if c_idx < len(src_row) else None
            if box is None:
                empty = Image.new("RGBA", (cell_w, cell_h), (0, 0, 0, 0))
                row_cells.append(empty)
                continue
            cropped = cleaned.crop(box)
            cell, clipped = _place_trimmed_in_cell(
                cropped, cell_w, cell_h, (foot_x, foot_y), fit_mode
            )
            if clipped:
                clipped_frames += 1
                warnings.append(
                    f"Frame (row={r_idx}, col={c_idx}) size {cropped.size[0]}x{cropped.size[1]} exceeds cell {cell_w}x{cell_h}; pass --fit downscale-nearest"
                )
            norm_img.alpha_composite(cell, (c_idx * cell_w, r_idx * cell_h))
            row_cells.append(cell)
            total_frames += 1
        onion_cells.append(row_cells)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    norm_img.save(out_path)

    if verify_out is not None:
        verify_out.parent.mkdir(parents=True, exist_ok=True)
        write_onion_skin_sheet(onion_cells, cell_w, cell_h, (foot_x, foot_y), verify_out)

    meta = {
        "kind": "synced_sheet",
        "mode": resolved_mode,
        "mode_reason": mode_reason,
        "detected_bg": detected_bg,
        "cols": target_cols,
        "rows": target_rows,
        "cell_size_px": [cell_w, cell_h],
        "pivot_norm": [foot_x / cell_w, 1.0 - (foot_y / cell_h)],
        "frames_placed": total_frames,
        "clipped_frames": clipped_frames,
        "warnings": warnings,
    }
    if out_meta is not None:
        out_meta.parent.mkdir(parents=True, exist_ok=True)
        out_meta.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    return meta


def normalize_single(
    raw_path: Path,
    out_path: Path,
    remove_bg_mode: str = "none",
    bg_tolerance: int = 12,
    alpha_cutoff: int = 16,
    grip_px: Optional[Tuple[int, int]] = None,
    extract_grip_marker: bool = False,
    grip_marker_hex: str = "#FF00FF",
    out_meta: Optional[Path] = None,
) -> Dict[str, Any]:
    raw = Image.open(raw_path).convert("RGBA")
    cleaned, detected_bg = remove_background(raw, remove_bg_mode, bg_tolerance, alpha_cutoff)

    marker_pos: Optional[Tuple[int, int]] = None
    if extract_grip_marker:
        cleaned_px = cleaned.load()
        mr = int(grip_marker_hex.lstrip("#")[0:2], 16)
        mg = int(grip_marker_hex.lstrip("#")[2:4], 16)
        mb = int(grip_marker_hex.lstrip("#")[4:6], 16)
        w, h = cleaned.size
        found: List[Tuple[int, int]] = []
        for y in range(h):
            for x in range(w):
                r, g, b, a = cleaned_px[x, y]
                if a > alpha_cutoff and (r, g, b) == (mr, mg, mb):
                    found.append((x, y))
        if len(found) == 1:
            mx, my = found[0]
            marker_pos = (mx, my)
            cleaned_px[mx, my] = (0, 0, 0, 0)
        elif found:
            mx = round(sum(p[0] for p in found) / len(found))
            my = round(sum(p[1] for p in found) / len(found))
            marker_pos = (mx, my)
            for fx, fy in found:
                cleaned_px[fx, fy] = (0, 0, 0, 0)

    bbox = _foreground_mask(cleaned, alpha_cutoff).getbbox()
    if bbox is None:
        bbox = (0, 0, cleaned.size[0], cleaned.size[1])
    cropped = cleaned.crop(bbox)
    cw, ch = cropped.size

    if marker_pos is not None:
        gx = marker_pos[0] - bbox[0]
        gy = marker_pos[1] - bbox[1]
    elif grip_px is not None:
        gx = grip_px[0] - bbox[0] if grip_px[0] >= bbox[0] and grip_px[0] < bbox[2] else grip_px[0]
        gy = grip_px[1] - bbox[1] if grip_px[1] >= bbox[1] and grip_px[1] < bbox[3] else grip_px[1]
    else:
        gx = cw / 2.0
        gy = ch * 0.75

    pivot_norm = [
        max(0.0, min(1.0, float(gx) / max(1, cw))),
        max(0.0, min(1.0, 1.0 - float(gy) / max(1, ch))),
    ]

    out_path.parent.mkdir(parents=True, exist_ok=True)
    cropped.save(out_path)

    meta = {
        "kind": "socket_sprite",
        "mode": "single",
        "detected_bg": detected_bg,
        "size_px": [cw, ch],
        "grip_px_trimmed": [gx, gy],
        "pivot_norm": pivot_norm,
        "warnings": [],
    }
    if out_meta is not None:
        out_meta.parent.mkdir(parents=True, exist_ok=True)
        out_meta.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    return meta


def render_preview(
    raw_path: Path,
    rig_cfg: Dict[str, Any],
    out_path: Path,
    mode: str = "auto",
    remove_bg_mode: str = "none",
    bg_tolerance: int = 12,
    alpha_cutoff: int = 16,
    merge_gap_px: int = 0,
    cols: Optional[int] = None,
    rows: Optional[int] = None,
    margin: Optional[int] = None,
    gutter: Optional[int] = None,
    grip_px: Optional[Tuple[int, int]] = None,
) -> Dict[str, Any]:
    raw = Image.open(raw_path).convert("RGBA")
    cleaned, detected_bg = remove_background(raw, remove_bg_mode, bg_tolerance, alpha_cutoff)

    resolved_mode = mode
    reason = "explicit"
    if mode == "auto":
        resolved_mode, reason = choose_auto_mode(cleaned, rig_cfg, alpha_cutoff)

    overlay = cleaned.copy()
    draw = ImageDraw.Draw(overlay)
    suggestions: List[str] = []
    if detected_bg:
        suggestions.append(f"--remove-bg {detected_bg}")

    cell_w, cell_h = int(rig_cfg["frame_size_px"][0]), int(rig_cfg["frame_size_px"][1])
    foot_x, foot_y = int(rig_cfg["foot_pivot_px"][0]), int(rig_cfg["foot_pivot_px"][1])
    expected_cols = int(rig_cfg.get("sheet_cols", 1))
    expected_rows = len(rig_cfg.get("directions", ["default"]))

    if resolved_mode == "single":
        bbox = _foreground_mask(cleaned, alpha_cutoff).getbbox() or (0, 0, *cleaned.size)
        draw.rectangle([bbox[0], bbox[1], bbox[2] - 1, bbox[3] - 1], outline=(0, 255, 100, 255))
        gx, gy = grip_px if grip_px is not None else ((bbox[0] + bbox[2]) // 2, int(bbox[1] + (bbox[3] - bbox[1]) * 0.75))
        draw.line([(gx - 4, gy), (gx + 4, gy)], fill=(255, 0, 255, 255), width=1)
        draw.line([(gx, gy - 4), (gx, gy + 4)], fill=(255, 0, 255, 255), width=1)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        overlay.save(out_path)
        return {
            "mode": "single",
            "mode_reason": reason,
            "detected_bg": detected_bg,
            "trimmed_size": [bbox[2] - bbox[0], bbox[3] - bbox[1]],
            "suggestions": suggestions,
        }

    if resolved_mode == "grid":
        rows_boxes = detect_grid_cells(
            cleaned, rig_cfg, cols=cols, rows=rows, margin=margin, gutter=gutter, alpha_cutoff=alpha_cutoff
        )
    else:
        rows_boxes = [
            [b for b in r]
            for r in detect_islands(cleaned, alpha_cutoff=alpha_cutoff, merge_gap_px=merge_gap_px)
        ]

    oversized = 0
    total_detected = 0
    for r_idx, row_boxes in enumerate(rows_boxes):
        non_empty = [b for b in row_boxes if b is not None]
        if non_empty:
            ry0 = min(b[1] for b in non_empty)
            ry1 = max(b[3] for b in non_empty)
            draw.rectangle([0, ry0, overlay.size[0] - 1, ry1 - 1], outline=(0, 220, 255, 140))

        for c_idx, box in enumerate(row_boxes):
            if box is None:
                continue
            total_detected += 1
            bw = box[2] - box[0]
            bh = box[3] - box[1]
            is_big = bw > cell_w or bh > cell_h
            if is_big:
                oversized += 1
            color = (255, 80, 60, 255) if is_big else (80, 255, 120, 255)
            draw.rectangle([box[0], box[1], box[2] - 1, box[3] - 1], outline=color, width=1)
            draw.text((box[0] + 2, max(0, box[1] - 11)), f"{r_idx}:{c_idx}", fill=(255, 255, 140, 255))

            cx = (box[0] + box[2]) // 2
            fx = cx - (cell_w // 2) + foot_x
            fy = box[3]
            draw.line([(fx - 3, fy), (fx + 3, fy)], fill=(255, 0, 255, 255), width=1)
            draw.line([(fx, fy - 3), (fx, fy + 3)], fill=(255, 0, 255, 255), width=1)

    if oversized > 0:
        suggestions.append("--fit downscale-nearest")
    if resolved_mode == "islands" and total_detected > expected_cols * expected_rows:
        suggestions.append("--merge-gap-px 4")
    if remove_bg_mode == "none" and raw.getpixel((0, 0))[3] > alpha_cutoff:
        suggestions.append("--remove-bg auto")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    overlay.save(out_path)
    return {
        "mode": resolved_mode,
        "mode_reason": reason,
        "detected_bg": detected_bg,
        "detected_rows": len(rows_boxes),
        "detected_frames": total_detected,
        "expected_grid": f"{expected_cols}x{expected_rows}",
        "oversized_frames": oversized,
        "suggestions": suggestions,
    }
