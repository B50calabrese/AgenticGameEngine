"""Image background cleanup, resizing, and onion-skin contact sheet utilities."""

from __future__ import annotations

from collections import deque
from typing import List, Optional, Tuple

from PIL import Image, ImageDraw


def parse_rgb_hex(hex_color: str) -> Tuple[int, int, int]:
    cleaned = hex_color.strip().lstrip("#")
    if len(cleaned) != 6:
        raise ValueError(f"Expected #RRGGBB color, got '{hex_color}'")
    return int(cleaned[0:2], 16), int(cleaned[2:4], 16), int(cleaned[4:6], 16)


def _color_within(c1: Tuple[int, int, int], c2: Tuple[int, int, int], tol: int) -> bool:
    return (
        abs(c1[0] - c2[0]) <= tol
        and abs(c1[1] - c2[1]) <= tol
        and abs(c1[2] - c2[2]) <= tol
    )


def remove_background(
    img: Image.Image,
    mode: str = "none",
    tolerance: int = 12,
    alpha_cutoff: int = 16,
) -> Tuple[Image.Image, Optional[str]]:
    """Strips border-connected background pixels while preserving interior highlights.

    Returns `(cleaned_rgba_image, detected_bg_hex_or_None)`.
    """
    rgba = img.convert("RGBA")
    if mode == "none":
        return rgba, None

    w, h = rgba.size
    if w == 0 or h == 0:
        return rgba, None

    px = rgba.load()
    target_rgb: Optional[Tuple[int, int, int]] = None

    if mode in ("auto", "corner"):
        corners = [px[0, 0], px[w - 1, 0], px[0, h - 1], px[w - 1, h - 1]]
        opaque_corners = [c[:3] for c in corners if c[3] > alpha_cutoff]
        if not opaque_corners:
            return rgba, None
        target_rgb = opaque_corners[0]
    else:
        target_rgb = parse_rgb_hex(mode)

    visited = bytearray(w * h)
    queue: deque[Tuple[int, int]] = deque()

    def try_seed(x: int, y: int) -> None:
        idx = y * w + x
        if visited[idx]:
            return
        r, g, b, a = px[x, y]
        if a <= alpha_cutoff or _color_within((r, g, b), target_rgb, tolerance):
            visited[idx] = 1
            queue.append((x, y))

    for x in range(w):
        try_seed(x, 0)
        try_seed(x, h - 1)
    for y in range(h):
        try_seed(0, y)
        try_seed(w - 1, y)

    while queue:
        cx, cy = queue.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
            if 0 <= nx < w and 0 <= ny < h:
                nidx = ny * w + nx
                if not visited[nidx]:
                    r, g, b, a = px[nx, ny]
                    if a <= alpha_cutoff or _color_within((r, g, b), target_rgb, tolerance):
                        visited[nidx] = 1
                        queue.append((nx, ny))

    detected_hex = f"#{target_rgb[0]:02X}{target_rgb[1]:02X}{target_rgb[2]:02X}"
    return rgba, detected_hex


def fit_frame_nearest(
    cropped: Image.Image,
    cell_w: int,
    cell_h: int,
    fit_mode: str,
) -> Tuple[Image.Image, bool]:
    """Optionally scales a cropped frame according to `fit_mode`.

    Returns `(result_image, was_clipped)`.
    """
    fw, fh = cropped.size
    if fw == 0 or fh == 0:
        return cropped, False

    if fw <= cell_w and fh <= cell_h:
        return cropped, False

    if fit_mode == "none":
        return cropped, True

    if fit_mode == "downscale-nearest":
        scale = min(cell_w / fw, cell_h / fh)
        nw = max(1, int(fw * scale))
        nh = max(1, int(fh * scale))
        return cropped.resize((nw, nh), Image.Resampling.NEAREST), False

    if fit_mode == "integer-scale":
        factor = 2
        while (fw // factor) > cell_w or (fh // factor) > cell_h:
            factor += 1
            if factor > max(fw, fh):
                break
        nw = max(1, fw // factor)
        nh = max(1, fh // factor)
        if nw > cell_w or nh > cell_h:
            return cropped, True
        return cropped.resize((nw, nh), Image.Resampling.NEAREST), False

    raise ValueError(f"Unknown fit mode: {fit_mode}")


def write_onion_skin_sheet(
    cells: List[List[Image.Image]],
    cell_w: int,
    cell_h: int,
    foot_pivot_px: Tuple[int, int],
    out_path,
) -> None:
    """Renders an onion-skin verification contact sheet overlaying frame 0 on every frame."""
    rows = len(cells)
    cols = max((len(r) for r in cells), default=1)
    sheet = Image.new("RGBA", (cols * cell_w, rows * cell_h), (28, 30, 38, 255))

    for r_idx, row_frames in enumerate(cells):
        if not row_frames:
            continue
        ghost = row_frames[0].copy()
        r_ch, g_ch, b_ch, a_ch = ghost.split()
        ghost = Image.merge(
            "RGBA", (r_ch, g_ch, b_ch, a_ch.point(lambda v: int(v * 0.35)))
        )

        for c_idx, frame in enumerate(row_frames):
            ox = c_idx * cell_w
            oy = r_idx * cell_h
            sheet.alpha_composite(ghost, (ox, oy))
            sheet.alpha_composite(frame, (ox, oy))

            draw = ImageDraw.Draw(sheet)
            fx = ox + foot_pivot_px[0]
            fy = oy + foot_pivot_px[1]
            draw.line([(fx - 3, fy), (fx + 3, fy)], fill=(255, 0, 255, 220), width=1)
            draw.line([(fx, fy - 3), (fx, fy + 3)], fill=(255, 0, 255, 220), width=1)
            draw.rectangle([ox, oy, ox + cell_w - 1, oy + cell_h - 1], outline=(70, 76, 92, 180))

    sheet.save(out_path)
