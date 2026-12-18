"""Preset rig configurations, starter sprite_pack.json recipes, templates, and swatches."""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any, Dict, Tuple

from PIL import Image, ImageDraw


PRESET_DEFINITIONS: Dict[str, Dict[str, Any]] = {
    "iso-4way": {
        "directions": ["SE", "SW", "NW", "NE"],
        "layers": ["back_cloak", "body", "armor", "helm", "off_hand", "main_hand", "front_fx"],
        "sockets": {
            "main_hand": {"anchor_rgb": "#FF00FF", "tip_rgb": "#00FFFF"},
            "off_hand": {"anchor_rgb": "#00FF00", "tip_rgb": "#FFFF00"},
            "helm_crest": {"anchor_rgb": "#FF8000"},
            "muzzle_fx": {"anchor_rgb": "#FF0000"},
        },
        "draw_order": {
            "SE": ["back_cloak", "body", "armor", "helm", "off_hand", "main_hand", "front_fx"],
            "SW": ["back_cloak", "body", "armor", "helm", "off_hand", "main_hand", "front_fx"],
            "NW": ["main_hand", "off_hand", "body", "armor", "helm", "back_cloak", "front_fx"],
            "NE": ["off_hand", "main_hand", "body", "armor", "helm", "back_cloak", "front_fx"],
        },
    },
    "topdown-4way": {
        "directions": ["S", "W", "N", "E"],
        "layers": ["back", "body", "outfit", "hat", "off_hand", "main_hand", "fx"],
        "sockets": {
            "main_hand": {"anchor_rgb": "#FF00FF", "tip_rgb": "#00FFFF"},
            "off_hand": {"anchor_rgb": "#00FF00", "tip_rgb": "#FFFF00"},
            "fx_origin": {"anchor_rgb": "#FF0000"},
        },
        "draw_order": {
            "S": ["back", "body", "outfit", "hat", "off_hand", "main_hand", "fx"],
            "W": ["back", "body", "outfit", "hat", "off_hand", "main_hand", "fx"],
            "N": ["main_hand", "off_hand", "body", "outfit", "hat", "back", "fx"],
            "E": ["off_hand", "main_hand", "body", "outfit", "hat", "back", "fx"],
        },
    },
    "rts-8way": {
        "directions": ["S", "SW", "W", "NW", "N", "NE", "E", "SE"],
        "layers": ["shadow", "chassis", "armor", "turret", "muzzle_fx"],
        "sockets": {
            "turret_mount": {"anchor_rgb": "#FF00FF", "tip_rgb": "#00FFFF"},
            "muzzle_a": {"anchor_rgb": "#FF0000", "tip_rgb": "#FF8000"},
            "muzzle_b": {"anchor_rgb": "#00FF00", "tip_rgb": "#FFFF00"},
        },
        "draw_order": {
            d: ["shadow", "chassis", "armor", "turret", "muzzle_fx"]
            for d in ["S", "SW", "W", "NW", "N", "NE", "E", "SE"]
        },
    },
    "sidescroll-2way": {
        "directions": ["R", "L"],
        "layers": ["cape", "body", "armor", "weapon", "fx"],
        "sockets": {
            "hand": {"anchor_rgb": "#FF00FF", "tip_rgb": "#00FFFF"},
            "muzzle": {"anchor_rgb": "#FF0000"},
        },
        "draw_order": {
            "R": ["cape", "body", "armor", "weapon", "fx"],
            "L": ["cape", "body", "armor", "weapon", "fx"],
        },
    },
    "custom": {
        "directions": ["default"],
        "layers": ["base", "overlay", "attachment"],
        "sockets": {
            "attach_a": {"anchor_rgb": "#FF00FF", "tip_rgb": "#00FFFF"},
        },
        "draw_order": {
            "default": ["base", "overlay", "attachment"],
        },
    },
}


def parse_cell_size(spec: str) -> Tuple[int, int]:
    parts = spec.lower().strip().split("x")
    if len(parts) != 2:
        raise ValueError(f"Expected WxH cell dimensions (e.g. 48x48), got '{spec}'")
    w = int(parts[0])
    h = int(parts[1])
    if w <= 0 or h <= 0:
        raise ValueError("Cell width and height must be positive integers")
    return w, h


def _parse_hex(color_str: str) -> Tuple[int, int, int]:
    s = color_str.lstrip("#")
    return int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16)


def generate_socket_legend(rig_cfg: Dict[str, Any], out_path: Path) -> None:
    sockets: Dict[str, Dict[str, str]] = rig_cfg.get("sockets", {})
    row_h = 34
    width = 460
    height = max(80, 46 + len(sockets) * row_h)
    img = Image.new("RGBA", (width, height), (24, 26, 34, 255))
    draw = ImageDraw.Draw(img)

    title = f"Socket Marker Swatches ({rig_cfg['rig_id']}) - Eyedropper Exact RGB"
    draw.text((12, 10), title, fill=(240, 232, 200, 255))

    y = 38
    for name, markers in sockets.items():
        anchor_hex = markers.get("anchor_rgb", "#FF00FF")
        tip_hex = markers.get("tip_rgb")
        a_rgb = _parse_hex(anchor_hex)
        draw.rectangle([14, y, 36, y + 22], fill=a_rgb + (255,), outline=(220, 220, 220, 255))
        if tip_hex:
            t_rgb = _parse_hex(tip_hex)
            draw.rectangle([44, y, 66, y + 22], fill=t_rgb + (255,), outline=(220, 220, 220, 255))
            label = f"{name}: Anchor {anchor_hex}  |  Tip {tip_hex}"
        else:
            label = f"{name}: Anchor {anchor_hex}  (point only)"
        draw.text((78, y + 5), label, fill=(228, 232, 240, 255))
        y += row_h

    img.save(out_path)


def init_rig_project(
    preset: str,
    cell_size: Tuple[int, int],
    cols: int,
    out_dir: Path,
    rig_id: str = "",
) -> Dict[str, Path]:
    if preset not in PRESET_DEFINITIONS:
        raise ValueError(f"Unknown preset '{preset}'. Choose from: {', '.join(PRESET_DEFINITIONS)}")
    if cols <= 0:
        raise ValueError("--cols must be > 0")

    tpl = PRESET_DEFINITIONS[preset]
    cell_w, cell_h = cell_size
    resolved_rig_id = rig_id.strip() or f"{preset.replace('-', '_')}_{cell_w}x{cell_h}"

    out_dir.mkdir(parents=True, exist_ok=True)
    raw_sheets = out_dir / "raw" / "sheets"
    raw_sprites = out_dir / "raw" / "sprites"
    packed_dir = out_dir / "packed"
    raw_sheets.mkdir(parents=True, exist_ok=True)
    raw_sprites.mkdir(parents=True, exist_ok=True)
    packed_dir.mkdir(parents=True, exist_ok=True)

    foot_x = cell_w // 2
    foot_y = max(1, cell_h - max(2, cell_h // 8))

    default_idle_frames = min(4, cols)
    clips: Dict[str, Any] = {
        "idle": {
            "start_col": 0,
            "frame_count": default_idle_frames,
            "fps": 6.0,
            "loop": True,
            "events": [],
        }
    }
    if cols > default_idle_frames:
        clips["action"] = {
            "start_col": default_idle_frames,
            "frame_count": cols - default_idle_frames,
            "fps": 10.0,
            "loop": False,
            "events": [{"frame": 0, "event": "action_start"}],
        }

    rig_cfg: Dict[str, Any] = {
        "schema_version": 1,
        "rig_id": resolved_rig_id,
        "frame_size_px": [cell_w, cell_h],
        "foot_pivot_px": [foot_x, foot_y],
        "sheet_cols": cols,
        "directions": tpl["directions"],
        "layers": tpl["layers"],
        "sockets": tpl["sockets"],
        "draw_order": tpl["draw_order"],
        "clips": clips,
        "z_overrides": {},
    }

    rig_path = out_dir / "rig_config.json"
    rig_path.write_text(json.dumps(rig_cfg, indent=2) + "\n", encoding="utf-8")

    sockets_tpl_path = out_dir / f"{resolved_rig_id}_sockets_template.png"
    tpl_w = cols * cell_w
    tpl_h = len(tpl["directions"]) * cell_h
    Image.new("RGBA", (tpl_w, tpl_h), (0, 0, 0, 0)).save(sockets_tpl_path)

    legend_path = out_dir / f"{resolved_rig_id}_sockets_legend.png"
    generate_socket_legend(rig_cfg, legend_path)

    recipe = {
        "schema_version": 1,
        "rig_config": "rig_config.json",
        "sockets_img": f"{resolved_rig_id}_sockets_template.png",
        "assets": [],
        "output": {
            "atlas_dir": "packed",
            "atlas_name": f"{resolved_rig_id}_atlas",
            "pad_px": 1,
            "extrude_edge": False,
            "flip_uv_y": True,
            "sockets_out": f"packed/{resolved_rig_id}.sockets.json",
            "atlas_out": f"packed/{resolved_rig_id}_atlas.atlas.json",
            "catalog_out": "packed/visual_catalog.json",
            "asset_ids_out": "packed/AssetIds.h",
        },
    }
    recipe_path = out_dir / "sprite_pack.json"
    recipe_path.write_text(json.dumps(recipe, indent=2) + "\n", encoding="utf-8")

    return {
        "rig_config": rig_path,
        "recipe": recipe_path,
        "sockets_template": sockets_tpl_path,
        "sockets_legend": legend_path,
    }
