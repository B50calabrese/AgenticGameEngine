"""Power-of-two shelf atlas packer emitting `*.atlas.json` and optional `AssetIds.h`."""

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from PIL import Image


@dataclass
class PackInputItem:
    region_id: str
    image_path: Path
    pivot_norm: Tuple[float, float]
    is_sheet: bool
    cols: int = 1
    rows: int = 1
    cell_size_px: Tuple[int, int] = (0, 0)


def _next_pow2(n: int) -> int:
    p = 1
    while p < n:
        p *= 2
    return max(16, p)


def _try_shelf_layout(
    items: List[Tuple[PackInputItem, Image.Image]],
    atlas_w: int,
    pad_px: int,
) -> Optional[Tuple[int, Dict[str, Tuple[int, int, int, int]]]]:
    x = pad_px
    y = pad_px
    row_h = 0
    placements: Dict[str, Tuple[int, int, int, int]] = {}

    for item, img in items:
        rw, rh = img.size
        if rw + 2 * pad_px > atlas_w:
            return None
        if x + rw + pad_px > atlas_w:
            x = pad_px
            y += row_h + pad_px
            row_h = 0
        placements[item.region_id] = (x, y, rw, rh)
        x += rw + pad_px
        row_h = max(row_h, rh)

    total_h = y + row_h + pad_px
    return _next_pow2(total_h), placements


def _extrude_borders(atlas: Image.Image, src: Image.Image, x: int, y: int, pad: int) -> None:
    if pad <= 0:
        return
    w, h = src.size
    if w == 0 or h == 0:
        return
    top = src.crop((0, 0, w, 1))
    bot = src.crop((0, h - 1, w, h))
    left = src.crop((0, 0, 1, h))
    right = src.crop((w - 1, 0, w, h))
    for i in range(1, pad + 1):
        if y - i >= 0:
            atlas.paste(top, (x, y - i))
        if y + h - 1 + i < atlas.size[1]:
            atlas.paste(bot, (x, y + h - 1 + i))
        if x - i >= 0:
            atlas.paste(left, (x - i, y))
        if x + w - 1 + i < atlas.size[0]:
            atlas.paste(right, (x + w - 1 + i, y))


def pack_atlas(
    items: List[PackInputItem],
    out_dir: Path,
    atlas_name: str,
    pad_px: int = 1,
    extrude_edge: bool = False,
    flip_uv_y: bool = True,
    texture_path_override: Optional[str] = None,
) -> Dict[str, Any]:
    loaded: List[Tuple[PackInputItem, Image.Image]] = []
    for item in items:
        img = Image.open(item.image_path).convert("RGBA")
        loaded.append((item, img))

    loaded.sort(key=lambda pair: (-pair[1].size[1], -pair[1].size[0], pair[0].region_id))

    total_area = sum((img.size[0] + 2 * pad_px) * (img.size[1] + 2 * pad_px) for _, img in loaded)
    min_side = _next_pow2(max([img.size[0] + 2 * pad_px for _, img in loaded] + [int(total_area ** 0.5)]))

    best_w = min_side
    best_h = 0
    best_placements: Dict[str, Tuple[int, int, int, int]] = {}

    side = min_side
    while side <= 8192:
        res = _try_shelf_layout(loaded, side, pad_px)
        if res is not None:
            best_h, best_placements = res
            best_w = side
            if best_h <= best_w * 2:
                break
        side *= 2

    if not best_placements and loaded:
        raise RuntimeError("Failed to pack items into 8192px atlas")

    atlas_w = max(16, best_w)
    atlas_h = max(16, best_h)
    atlas_img = Image.new("RGBA", (atlas_w, atlas_h), (0, 0, 0, 0))

    regions_json: Dict[str, Any] = {}
    for item, img in loaded:
        rx, ry, rw, rh = best_placements[item.region_id]
        atlas_img.paste(img, (rx, ry))
        if extrude_edge and pad_px > 0:
            _extrude_borders(atlas_img, img, rx, ry, pad_px)

        u0 = rx / atlas_w
        u1 = (rx + rw) / atlas_w
        if flip_uv_y:
            v0 = 1.0 - (ry + rh) / atlas_h
            v1 = 1.0 - ry / atlas_h
        else:
            v0 = ry / atlas_h
            v1 = (ry + rh) / atlas_h

        region_entry: Dict[str, Any] = {
            "px": [rx, ry, rw, rh],
            "uv_min": [round(u0, 6), round(v0, 6)],
            "uv_max": [round(u1, 6), round(v1, 6)],
            "pivot": [round(item.pivot_norm[0], 6), round(item.pivot_norm[1], 6)],
            "is_sheet": item.is_sheet,
        }
        if item.is_sheet:
            region_entry["cols"] = item.cols
            region_entry["rows"] = item.rows
            region_entry["cell_size_px"] = [item.cell_size_px[0], item.cell_size_px[1]]
        regions_json[item.region_id] = region_entry

    out_dir.mkdir(parents=True, exist_ok=True)
    atlas_png_path = out_dir / f"{atlas_name}.png"
    atlas_img.save(atlas_png_path)

    atlas_manifest_path = out_dir / f"{atlas_name}.atlas.json"
    rel_tex = texture_path_override or f"{atlas_name}.png"
    manifest = {
        "schema_version": 1,
        "texture_path": rel_tex,
        "texture_width": atlas_w,
        "texture_height": atlas_h,
        "flip_uv_y": flip_uv_y,
        "regions": regions_json,
    }
    atlas_manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


def write_asset_ids_header(
    rig_cfg: Dict[str, Any],
    catalog_data: Dict[str, Any],
    out_path: Path,
) -> None:
    lines: List[str] = [
        "#ifndef GENERATED_SPRITE_ASSET_IDS_H_",
        "#define GENERATED_SPRITE_ASSET_IDS_H_",
        "",
        "namespace game_assets {",
        "",
        f"inline constexpr const char* kRigId = \"{rig_cfg['rig_id']}\";",
        "",
        "namespace visuals {",
    ]
    for v in catalog_data.get("visuals", []):
        ident = "".join(ch if ch.isalnum() else "_" for ch in v["visual_id"]).strip("_")
        lines.append(f"inline constexpr const char* k{ident} = \"{v['visual_id']}\";")
    lines.extend(["}  // namespace visuals", "", "}  // namespace game_assets", "", "#endif  // GENERATED_SPRITE_ASSET_IDS_H_", ""])
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines), encoding="utf-8")
