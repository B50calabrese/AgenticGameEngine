"""Data-driven socket extraction from marker PNG sheets into `*.sockets.json`."""

from __future__ import annotations

from collections import deque
import json
import math
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from PIL import Image


def _parse_rgb_hex(hex_str: str) -> Tuple[int, int, int]:
    s = hex_str.strip().lstrip("#")
    if len(s) != 6:
        raise ValueError(f"Invalid RGB hex '{hex_str}'")
    return int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16)


def _find_color_centroids(
    cell_px,
    cell_w: int,
    cell_h: int,
    target_rgb: Tuple[int, int, int],
) -> List[Tuple[float, float]]:
    """Returns centroid `(cx, cy)` per 8-connected cluster matching `target_rgb`."""
    visited = bytearray(cell_w * cell_h)
    centroids: List[Tuple[float, float]] = []

    for y in range(cell_h):
        for x in range(cell_w):
            idx = y * cell_w + x
            if visited[idx]:
                continue
            r, g, b, a = cell_px[x, y]
            if a == 0 or (r, g, b) != target_rgb:
                continue

            queue: deque[Tuple[int, int]] = deque([(x, y)])
            visited[idx] = 1
            sum_x = 0.0
            sum_y = 0.0
            count = 0

            while queue:
                cx, cy = queue.popleft()
                sum_x += cx + 0.5
                sum_y += cy + 0.5
                count += 1
                for dy in (-1, 0, 1):
                    ny = cy + dy
                    if not (0 <= ny < cell_h):
                        continue
                    for dx in (-1, 0, 1):
                        if dx == 0 and dy == 0:
                            continue
                        nx = cx + dx
                        if 0 <= nx < cell_w:
                            nidx = ny * cell_w + nx
                            if not visited[nidx]:
                                nr, ng, nb, na = cell_px[nx, ny]
                                if na > 0 and (nr, ng, nb) == target_rgb:
                                    visited[nidx] = 1
                                    queue.append((nx, ny))

            if count > 0:
                centroids.append((sum_x / count, sum_y / count))

    return centroids


def extract_sockets(
    rig_cfg: Dict[str, Any],
    sockets_img_path: Optional[Path],
    out_path: Path,
) -> Dict[str, Any]:
    cell_w, cell_h = int(rig_cfg["frame_size_px"][0]), int(rig_cfg["frame_size_px"][1])
    sheet_cols = int(rig_cfg["sheet_cols"])
    directions: List[str] = list(rig_cfg["directions"])
    sheet_rows = len(directions)
    layers: List[str] = list(rig_cfg["layers"])
    sockets_cfg: Dict[str, Dict[str, str]] = rig_cfg.get("sockets", {})
    clips_cfg: Dict[str, Dict[str, Any]] = rig_cfg.get("clips", {})
    z_overrides: Dict[str, Any] = rig_cfg.get("z_overrides", {})

    sockets_img: Optional[Image.Image] = None
    if sockets_img_path is not None and sockets_img_path.exists():
        sockets_img = Image.open(sockets_img_path).convert("RGBA")
        expected_w = sheet_cols * cell_w
        expected_h = sheet_rows * cell_h
        if sockets_img.size != (expected_w, expected_h):
            raise ValueError(
                f"Sockets image dimensions {sockets_img.size[0]}x{sockets_img.size[1]} "
                f"do not match expected {expected_w}x{expected_h}"
            )

    # Validate RGB keys are unique across sockets
    rgb_to_owner: Dict[Tuple[int, int, int], str] = {}
    parsed_markers: Dict[str, Tuple[Tuple[int, int, int], Optional[Tuple[int, int, int]]]] = {}
    for sock_name, marker_def in sockets_cfg.items():
        a_rgb = _parse_rgb_hex(marker_def["anchor_rgb"])
        if a_rgb in rgb_to_owner:
            raise ValueError(
                f"Duplicate anchor_rgb {marker_def['anchor_rgb']} used by '{rgb_to_owner[a_rgb]}' and '{sock_name}'"
            )
        rgb_to_owner[a_rgb] = sock_name
        t_rgb: Optional[Tuple[int, int, int]] = None
        if marker_def.get("tip_rgb"):
            t_rgb = _parse_rgb_hex(marker_def["tip_rgb"])
            if t_rgb in rgb_to_owner:
                raise ValueError(
                    f"Duplicate marker RGB {marker_def['tip_rgb']} used by '{rgb_to_owner[t_rgb]}' and '{sock_name}'"
                )
            rgb_to_owner[t_rgb] = f"{sock_name}.tip"
        parsed_markers[sock_name] = (a_rgb, t_rgb)

    clips_out: List[Dict[str, Any]] = []
    poses_out: Dict[str, Any] = {}

    for clip_name, clip_def in clips_cfg.items():
        start_col = int(clip_def["start_col"])
        frame_count = int(clip_def["frame_count"])
        clips_out.append(
            {
                "name": clip_name,
                "start_col": start_col,
                "frame_count": frame_count,
                "fps": float(clip_def.get("fps", 8.0)),
                "loop": bool(clip_def.get("loop", True)),
                "events": list(clip_def.get("events", [])),
            }
        )

        if sockets_img is None:
            continue

        clip_poses: Dict[str, Any] = {}
        for dir_idx, dir_name in enumerate(directions):
            dir_poses: Dict[str, Any] = {}
            for frame_idx in range(frame_count):
                col = start_col + frame_idx
                cx0 = col * cell_w
                cy0 = dir_idx * cell_h
                cell_img = sockets_img.crop((cx0, cy0, cx0 + cell_w, cy0 + cell_h))
                cell_px = cell_img.load()

                frame_map: Dict[str, Any] = {}
                for sock_name, (a_rgb, t_rgb) in parsed_markers.items():
                    anchors = _find_color_centroids(cell_px, cell_w, cell_h, a_rgb)
                    if len(anchors) > 1:
                        raise ValueError(
                            f"Duplicate anchor markers ({len(anchors)}) for socket '{sock_name}' "
                            f"in clip='{clip_name}', dir='{dir_name}', frame={frame_idx}"
                        )
                    if not anchors:
                        continue
                    ax, ay = anchors[0]
                    rot_deg = 0.0
                    if t_rgb is not None:
                        tips = _find_color_centroids(cell_px, cell_w, cell_h, t_rgb)
                        if len(tips) > 1:
                            raise ValueError(
                                f"Duplicate tip markers ({len(tips)}) for socket '{sock_name}' "
                                f"in clip='{clip_name}', dir='{dir_name}', frame={frame_idx}"
                            )
                        if tips:
                            tx, ty = tips[0]
                            dx_gl = tx - ax
                            dy_gl = ay - ty  # Flip image Y-down to OpenGL Y-up
                            rot_deg = math.degrees(math.atan2(dy_gl, dx_gl))

                    zb = int(
                        z_overrides.get(clip_name, {}).get(dir_name, {}).get(sock_name, 0)
                    )
                    zb = max(-16, min(16, zb))
                    frame_map[sock_name] = {
                        "pos": [round(ax, 3), round(ay, 3)],
                        "rot": round(rot_deg, 3),
                        "z_bias": zb,
                        "visible": True,
                    }

                if frame_map:
                    dir_poses[str(frame_idx)] = frame_map
            if dir_poses:
                clip_poses[dir_name] = dir_poses
        if clip_poses:
            poses_out[clip_name] = clip_poses

    payload = {
        "schema_version": 1,
        "rig_id": rig_cfg["rig_id"],
        "frame_size_px": rig_cfg["frame_size_px"],
        "foot_pivot_px": rig_cfg["foot_pivot_px"],
        "sheet_cols": sheet_cols,
        "sheet_rows": sheet_rows,
        "directions": directions,
        "layers": layers,
        "sockets": list(sockets_cfg.keys()),
        "draw_order": rig_cfg["draw_order"],
        "clips": clips_out,
        "poses": poses_out,
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    return payload
