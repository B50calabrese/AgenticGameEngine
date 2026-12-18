#!/usr/bin/env python3
"""General-purpose sprite-sheet and tileset packer using Pillow.

Slices a uniform grid sprite sheet, optionally strips solid border backgrounds
via 4-connected flood-fill (preserving interior bright highlights), trims each
frame's bounding box, scales cleanly with Image.Resampling.NEAREST, stitches an
RGBA PNG atlas, and emits a bottom-left OpenGL UV JSON manifest compatible with
tools/age_cli/age_tool.py atlas-convert.
"""

import argparse
from collections import deque
import json
from pathlib import Path
import sys
from typing import Any, Dict, List, Optional, Tuple

try:
    from PIL import Image
except ImportError:
    sys.stderr.write(
        "Pillow is required for tools/sheet_packer/pack_sheet.py.\n"
        "Install it with: pip install -r tools/sheet_packer/requirements.txt\n"
    )
    sys.exit(1)


def floodfill_strip_border_bg(cell: Image.Image, threshold: int = 242) -> Image.Image:
    """Clears exterior near-white background connected to cell borders.

    Starts a 4-connected BFS from all four edges of the cell through pixels that
    are already transparent (alpha == 0) or have all RGB channels >= threshold.
    Sets visited pixels' alpha to 0 while preserving isolated interior highlights.
    """
    rgba = cell.convert("RGBA")
    w, h = rgba.size
    if w <= 0 or h <= 0:
        return rgba

    px = rgba.load()
    visited = bytearray(w * h)
    queue: deque = deque()

    def is_bg_candidate(x: int, y: int) -> bool:
        r, g, b, a = px[x, y]
        if a == 0:
            return True
        return r >= threshold and g >= threshold and b >= threshold

    def try_push(x: int, y: int) -> None:
        idx = y * w + x
        if visited[idx]:
            return
        if is_bg_candidate(x, y):
            visited[idx] = 1
            queue.append((x, y))

    for x in range(w):
        try_push(x, 0)
        try_push(x, h - 1)
    for y in range(1, h - 1):
        try_push(0, y)
        try_push(w - 1, y)

    while queue:
        cx, cy = queue.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        if cx > 0:
            try_push(cx - 1, cy)
        if cx + 1 < w:
            try_push(cx + 1, cy)
        if cy > 0:
            try_push(cx, cy - 1)
        if cy + 1 < h:
            try_push(cx, cy + 1)

    return rgba


def trim_and_fit_cell(
    cell: Image.Image,
    cell_w: int,
    cell_h: int,
    anchor: str = "bottom",
    floodfill_bg: bool = True,
    bg_threshold: int = 242,
) -> Tuple[Image.Image, bool]:
    """Extracts trimmed content from a raw cell and fits it into (cell_w, cell_h).

    Returns (fitted_rgba_cell, is_non_empty).
    """
    if anchor not in ("bottom", "center"):
        raise ValueError(f"Unsupported anchor '{anchor}' (expected 'bottom' or 'center')")

    cleaned = (
        floodfill_strip_border_bg(cell, threshold=bg_threshold)
        if floodfill_bg
        else cell.convert("RGBA")
    )
    out = Image.new("RGBA", (cell_w, cell_h), (0, 0, 0, 0))
    bbox = cleaned.getbbox()
    if bbox is None:
        return out, False

    cropped = cleaned.crop(bbox)
    bw, bh = cropped.size
    if bw <= 0 or bh <= 0:
        return out, False

    scale = min(float(cell_w) / float(bw), float(cell_h) / float(bh))
    nw = max(1, min(cell_w, int(round(float(bw) * scale))))
    nh = max(1, min(cell_h, int(round(float(bh) * scale))))
    resized = cropped.resize((nw, nh), Image.Resampling.NEAREST)

    ox = (cell_w - nw) // 2
    oy = (cell_h - nh) if anchor == "bottom" else (cell_h - nh) // 2
    out.paste(resized, (ox, oy), resized)
    return out, True


def cell_uv_bottom_left(
    col: int,
    row: int,
    cell_w: int,
    cell_h: int,
    atlas_w: int,
    atlas_h: int,
) -> Tuple[List[float], List[float]]:
    """Computes bottom-left OpenGL UV bounds matching stbi_set_flip_vertically_on_load(1)."""
    u0 = float(col * cell_w) / float(atlas_w)
    u1 = float((col + 1) * cell_w) / float(atlas_w)
    v0 = 1.0 - float((row + 1) * cell_h) / float(atlas_h)
    v1 = 1.0 - float(row * cell_h) / float(atlas_h)
    return [round(u0, 6), round(v0, 6)], [round(u1, 6), round(v1, 6)]


def _build_default_clips(
    rows: int,
    cols: int,
    cell_w: int,
    cell_h: int,
    atlas_w: int,
    atlas_h: int,
    non_empty_grid: List[List[bool]],
    fps: float = 8.0,
) -> Tuple[str, Dict[str, Any]]:
    clips: Dict[str, Any] = {}
    default_clip = ""
    frame_duration = 1.0 / fps if fps > 0.0 else 0.125

    for r in range(rows):
        count = 0
        for c in range(cols):
            if non_empty_grid[r][c]:
                count += 1
        if count == 0:
            continue
        clip_name = "default" if rows == 1 else f"row_{r}"
        if not default_clip:
            default_clip = clip_name
        frames: List[Dict[str, Any]] = []
        for c in range(cols):
            if not non_empty_grid[r][c]:
                continue
            uv_min, uv_max = cell_uv_bottom_left(c, r, cell_w, cell_h, atlas_w, atlas_h)
            frames.append(
                {
                    "uv_min": uv_min,
                    "uv_max": uv_max,
                    "duration": round(frame_duration, 6),
                    "event_name": "",
                }
            )
        clips[clip_name] = {
            "frame_count": len(frames),
            "fps": fps,
            "loop": True,
            "row": r,
            "total_rows": rows,
            "next_clip": "",
            "frames": frames,
        }

    if not clips:
        uv_min, uv_max = cell_uv_bottom_left(0, 0, cell_w, cell_h, atlas_w, atlas_h)
        default_clip = "default"
        clips["default"] = {
            "frame_count": 1,
            "fps": fps,
            "loop": True,
            "row": 0,
            "total_rows": rows,
            "next_clip": "",
            "frames": [
                {
                    "uv_min": uv_min,
                    "uv_max": uv_max,
                    "duration": round(frame_duration, 6),
                    "event_name": "",
                }
            ],
        }
    return default_clip, clips


def _build_configured_clips(
    clips_cfg: Dict[str, Any],
    default_clip_cfg: Optional[str],
    rows: int,
    cols: int,
    cell_w: int,
    cell_h: int,
    atlas_w: int,
    atlas_h: int,
) -> Tuple[str, Dict[str, Any]]:
    clips: Dict[str, Any] = {}
    first_name = ""
    for clip_name, spec in clips_cfg.items():
        if not first_name:
            first_name = clip_name
        row = int(spec.get("row", 0))
        start_col = int(spec.get("col", 0))
        frame_count = max(1, int(spec.get("frame_count", cols - start_col)))
        fps = float(spec.get("fps", 8.0))
        loop = bool(spec.get("loop", True))
        next_clip = str(spec.get("next_clip", ""))
        flip_x = bool(spec.get("flip_x", False))
        flip_y = bool(spec.get("flip_y", False))
        durations = spec.get("durations", [])
        events = spec.get("events", {})
        default_dur = 1.0 / fps if fps > 0.0 else 0.125

        frames: List[Dict[str, Any]] = []
        for idx in range(frame_count):
            c = start_col + idx
            r = row
            while c >= cols:
                c -= cols
                r += 1
            uv_min, uv_max = cell_uv_bottom_left(c, r, cell_w, cell_h, atlas_w, atlas_h)
            dur = (
                float(durations[idx])
                if isinstance(durations, list) and idx < len(durations)
                else default_dur
            )
            ev = ""
            if isinstance(events, dict):
                ev = str(events.get(str(idx), ""))
            frames.append(
                {
                    "uv_min": uv_min,
                    "uv_max": uv_max,
                    "duration": round(dur, 6),
                    "event_name": ev,
                }
            )

        clips[clip_name] = {
            "frame_count": frame_count,
            "fps": fps,
            "loop": loop,
            "row": row,
            "total_rows": rows,
            "next_clip": next_clip,
            "flip_x": flip_x,
            "flip_y": flip_y,
            "frames": frames,
        }

    default_clip = default_clip_cfg if default_clip_cfg in clips else first_name
    return default_clip, clips


def pack_sheet(
    input_path: Path,
    cols: int,
    rows: int,
    cell_w: int,
    cell_h: int,
    out_png: Path,
    out_json: Optional[Path] = None,
    anchor: str = "bottom",
    floodfill_bg: bool = True,
    bg_threshold: int = 242,
    texture_path: Optional[str] = None,
    default_clip: Optional[str] = None,
    clips_cfg: Optional[Dict[str, Any]] = None,
    default_fps: float = 8.0,
) -> Dict[str, Any]:
    """Packs a raw sprite sheet grid into a packed RGBA atlas + UV manifest."""
    if cols <= 0 or rows <= 0 or cell_w <= 0 or cell_h <= 0:
        raise ValueError("cols, rows, cell_w, and cell_h must all be > 0")

    src = Image.open(input_path).convert("RGBA")
    src_w, src_h = src.size

    atlas_w = cols * cell_w
    atlas_h = rows * cell_h
    atlas = Image.new("RGBA", (atlas_w, atlas_h), (0, 0, 0, 0))
    non_empty_grid: List[List[bool]] = [[False] * cols for _ in range(rows)]

    for r in range(rows):
        y0 = int(round(float(r) * float(src_h) / float(rows)))
        y1 = int(round(float(r + 1) * float(src_h) / float(rows)))
        for c in range(cols):
            x0 = int(round(float(c) * float(src_w) / float(cols)))
            x1 = int(round(float(c + 1) * float(src_w) / float(cols)))
            raw_cell = src.crop((x0, y0, x1, y1))
            fitted, non_empty = trim_and_fit_cell(
                raw_cell,
                cell_w=cell_w,
                cell_h=cell_h,
                anchor=anchor,
                floodfill_bg=floodfill_bg,
                bg_threshold=bg_threshold,
            )
            non_empty_grid[r][c] = non_empty
            atlas.paste(fitted, (c * cell_w, r * cell_h))

    out_png.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(out_png, format="PNG")

    if clips_cfg:
        resolved_default, clips = _build_configured_clips(
            clips_cfg,
            default_clip_cfg=default_clip,
            rows=rows,
            cols=cols,
            cell_w=cell_w,
            cell_h=cell_h,
            atlas_w=atlas_w,
            atlas_h=atlas_h,
        )
    else:
        resolved_default, clips = _build_default_clips(
            rows=rows,
            cols=cols,
            cell_w=cell_w,
            cell_h=cell_h,
            atlas_w=atlas_w,
            atlas_h=atlas_h,
            non_empty_grid=non_empty_grid,
            fps=default_fps,
        )

    pivot = [0.5, 0.0] if anchor == "bottom" else [0.5, 0.5]
    manifest: Dict[str, Any] = {
        "texture": texture_path if texture_path is not None else out_png.name,
        "image_width": atlas_w,
        "image_height": atlas_h,
        "origin": "bottom-left",
        "sprite_size": [cell_w, cell_h],
        "pivot": pivot,
        "cols": cols,
        "rows": rows,
        "default_clip": resolved_default,
        "clips": clips,
    }

    if out_json is not None:
        out_json.parent.mkdir(parents=True, exist_ok=True)
        out_json.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    return manifest


def _resolve_config_path(base_dir: Path, raw_path: str) -> Path:
    p = Path(raw_path)
    if p.is_absolute():
        return p
    candidate = base_dir / p
    if candidate.exists() or not p.exists():
        return candidate
    return p


def pack_from_config(config_path: Path) -> List[Dict[str, Any]]:
    cfg = json.loads(config_path.read_text(encoding="utf-8"))
    sheets = cfg.get("sheets")
    if not isinstance(sheets, list) or not sheets:
        raise ValueError("Pack config must contain a non-empty 'sheets' list")

    base_dir = config_path.resolve().parent
    manifests: List[Dict[str, Any]] = []
    for entry in sheets:
        in_path = _resolve_config_path(base_dir, str(entry["input"]))
        out_png = base_dir / str(entry["out_png"])
        out_json_raw = entry.get("out_json")
        out_json = (base_dir / str(out_json_raw)) if out_json_raw else None
        manifest = pack_sheet(
            input_path=in_path,
            cols=int(entry["cols"]),
            rows=int(entry["rows"]),
            cell_w=int(entry["cell_w"]),
            cell_h=int(entry["cell_h"]),
            out_png=out_png,
            out_json=out_json,
            anchor=str(entry.get("anchor", "bottom")),
            floodfill_bg=bool(entry.get("floodfill_bg", True)),
            bg_threshold=int(entry.get("bg_threshold", 242)),
            texture_path=entry.get("texture_path"),
            default_clip=entry.get("default_clip"),
            clips_cfg=entry.get("clips"),
            default_fps=float(entry.get("fps", 8.0)),
        )
        manifests.append(manifest)
    return manifests


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="pack_sheet.py",
        description="Pack uniform sprite-sheet/tileset grids into pixel-aligned RGBA atlases + bottom-left UV JSON manifests.",
    )
    parser.add_argument("--config", type=Path, default=None, help="Batch pack JSON config path.")
    parser.add_argument("--input", type=Path, default=None, help="Source sprite-sheet image path.")
    parser.add_argument("--cols", type=int, default=1, help="Grid columns.")
    parser.add_argument("--rows", type=int, default=1, help="Grid rows.")
    parser.add_argument("--cell-w", type=int, default=32, help="Output cell width in pixels.")
    parser.add_argument("--cell-h", type=int, default=32, help="Output cell height in pixels.")
    parser.add_argument(
        "--anchor",
        choices=("bottom", "center"),
        default="bottom",
        help="Cell alignment anchor (default: bottom).",
    )
    parser.add_argument(
        "--floodfill-bg",
        action="store_true",
        help="Strip near-white border background connected to cell edges via flood-fill.",
    )
    parser.add_argument(
        "--bg-threshold",
        type=int,
        default=242,
        help="RGB brightness threshold for border background stripping (default: 242).",
    )
    parser.add_argument("--out-png", type=Path, default=None, help="Output packed RGBA PNG path.")
    parser.add_argument("--out-json", type=Path, default=None, help="Output atlas JSON manifest path.")
    parser.add_argument("--texture-path", default=None, help="Texture path written inside JSON manifest.")
    return parser


def main(argv: Optional[List[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.config is not None:
        pack_from_config(args.config)
        return 0

    if args.input is None or args.out_png is None:
        parser.error("Single-sheet mode requires --input and --out-png (or pass --config).")

    pack_sheet(
        input_path=args.input,
        cols=args.cols,
        rows=args.rows,
        cell_w=args.cell_w,
        cell_h=args.cell_h,
        out_png=args.out_png,
        out_json=args.out_json,
        anchor=args.anchor,
        floodfill_bg=args.floodfill_bg,
        bg_threshold=args.bg_threshold,
        texture_path=args.texture_path,
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
