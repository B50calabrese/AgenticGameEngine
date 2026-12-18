#!/usr/bin/env python3
"""Generates procedural pixel-art assets for `tech_composite_sprites` and packs
them through `tools/sprite_pipeline/sprite_pack.py`.

Run from repository root:
  python3 demos/tech/composite_sprites/generate_demo_assets.py
"""

from __future__ import annotations

import json
import math
from pathlib import Path
import subprocess
import sys
from typing import Dict, List, Optional, Tuple

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parents[3]
SPRITE_PACK = REPO_ROOT / "tools" / "sprite_pipeline" / "sprite_pack.py"
ASSETS_DIR = Path(__file__).resolve().parent / "assets"
RIG_ID = "demo_knight"

DIRECTIONS = ["SE", "SW", "NW", "NE"]
CELL_W = 48
CELL_H = 48
COLS = 8  # 0..3 idle, 4..7 action
FOOT_X = 24
FOOT_Y = 42  # Bottom of boots touches y=41 so foot_pivot_px=[24, 42] aligns exact registration


def _run_pack(args: List[str]) -> None:
    cmd = [sys.executable, str(SPRITE_PACK)] + args
    subprocess.run(cmd, cwd=str(REPO_ROOT), check=True)


def _pose_params(dir_idx: int, col: int) -> Tuple[int, int, bool]:
    """Returns (dx_lean, dy_bob, is_action) for a given (dir_idx, col)."""
    is_action = col >= 4
    f = col - 4 if is_action else col
    dx = 0
    dy = 0
    if not is_action:
        dy = -1 if f in (1, 2) else 0
    else:
        sign_x = 1 if dir_idx in (0, 3) else -1
        lean = [0, 2, 3, 1][f]
        dx = sign_x * lean
        dy = -1 if f in (1, 2) else 0
    return dx, dy, is_action


def _draw_outline_rect(
    draw: ImageDraw.ImageDraw,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    fill: Tuple[int, int, int, int],
    outline: Tuple[int, int, int, int] = (24, 22, 32, 255),
) -> None:
    draw.rectangle([x0, y0, x1, y1], fill=fill, outline=outline)


def _generate_synced_sheets(raw_sheets_dir: Path) -> None:
    w = COLS * CELL_W
    h = len(DIRECTIONS) * CELL_H

    body_img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    armor_img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    cloak_img = Image.new("RGBA", (w, h), (0, 0, 0, 0))

    b_draw = ImageDraw.Draw(body_img)
    a_draw = ImageDraw.Draw(armor_img)
    c_draw = ImageDraw.Draw(cloak_img)

    for r_idx, dir_name in enumerate(DIRECTIONS):
        facing_front = dir_name in ("SE", "SW")
        facing_right = dir_name in ("SE", "NE")
        face_shift = 2 if facing_right else -2

        for col in range(COLS):
            ox = col * CELL_W
            oy = r_idx * CELL_H
            dx, dy, is_action = _pose_params(r_idx, col)
            cx = ox + FOOT_X + dx

            # Anchor bottom of silhouette at (oy + FOOT_Y - 1) = 41 on every cell
            # so tight bbox normalization aligns identically to foot_pivot_px [24, 42].
            foot_bottom = oy + FOOT_Y - 1
            hip_y = foot_bottom - 9
            torso_top = hip_y - 12 + dy
            head_top = torso_top - 10

            # --- 1. BODY SHEET ---
            # Boots & legs (legs span down to foot_bottom = 41)
            stride = 2 if is_action and (col in (5, 6)) else 0
            _draw_outline_rect(
                b_draw,
                cx - 5 - stride,
                hip_y,
                cx - 1,
                foot_bottom,
                (76, 56, 44, 255),
            )
            _draw_outline_rect(
                b_draw,
                cx + 1,
                hip_y,
                cx + 5 + stride,
                foot_bottom,
                (64, 46, 36, 255),
            )
            # Tunic torso
            _draw_outline_rect(
                b_draw,
                cx - 6,
                torso_top,
                cx + 6,
                hip_y + 1,
                (72, 118, 168, 255),
            )
            # Tunic shading & belt
            b_draw.rectangle([cx - 5, torso_top + 9, cx + 5, torso_top + 10], fill=(92, 68, 44, 255))
            # Head
            _draw_outline_rect(
                b_draw,
                cx - 5,
                head_top,
                cx + 5,
                torso_top,
                (232, 186, 148, 255),
            )
            if facing_front:
                # Hair cap on top & back side, eyes on facing side
                b_draw.rectangle([cx - 4, head_top + 1, cx + 4, head_top + 3], fill=(98, 62, 42, 255))
                eye_y = head_top + 5
                b_draw.point((cx + face_shift - 2, eye_y), fill=(26, 28, 40, 255))
                b_draw.point((cx + face_shift + 1, eye_y), fill=(26, 28, 40, 255))
                b_draw.point((cx + face_shift - 2, eye_y + 1), fill=(26, 28, 40, 255))
                b_draw.point((cx + face_shift + 1, eye_y + 1), fill=(26, 28, 40, 255))
            else:
                # Back of head hair covering most of cranium
                b_draw.rectangle([cx - 4, head_top + 1, cx + 4, torso_top - 2], fill=(92, 58, 40, 255))

            # --- 2. STEEL ARMOR SHEET (Full Harness: Cuirass + Pauldrons + Greaves) ---
            # Armored greaves reaching foot_bottom = 41 for identical registration
            _draw_outline_rect(
                a_draw,
                cx - 5 - stride,
                hip_y + 2,
                cx - 1,
                foot_bottom,
                (148, 162, 182, 255),
            )
            _draw_outline_rect(
                a_draw,
                cx + 1,
                hip_y + 2,
                cx + 5 + stride,
                foot_bottom,
                (128, 142, 162, 255),
            )
            # Steel cuirass + pauldrons
            _draw_outline_rect(
                a_draw,
                cx - 7,
                torso_top,
                cx + 7,
                hip_y + 2,
                (168, 182, 202, 255),
            )
            # Shoulder pauldrons
            _draw_outline_rect(
                a_draw,
                cx - 8,
                torso_top - 1,
                cx - 4,
                torso_top + 4,
                (198, 210, 226, 255),
            )
            _draw_outline_rect(
                a_draw,
                cx + 4,
                torso_top - 1,
                cx + 8,
                torso_top + 4,
                (198, 210, 226, 255),
            )
            # Gold trim & chest crest
            a_draw.rectangle([cx - 5, torso_top + 8, cx + 5, torso_top + 10], fill=(224, 178, 56, 255))
            if facing_front:
                a_draw.rectangle([cx - 2, torso_top + 2, cx + 2, torso_top + 6], fill=(224, 178, 56, 255))

            # --- 3. CRIMSON CLOAK SHEET ---
            # Billows outward on action frames; reaches foot_bottom = 41 so registration stays exact.
            billow = 2 if (col % 2 == 1) else 0
            if is_action:
                billow += 3
            cloak_shift = -2 if facing_right else 2
            cx0 = cx - 8 + cloak_shift - billow // 2
            cx1 = cx + 8 + cloak_shift + billow // 2
            _draw_outline_rect(
                c_draw,
                cx0,
                torso_top - 1,
                cx1,
                foot_bottom,
                (166, 36, 48, 255),
            )
            # Cloak highlight fold & gold clasp
            c_draw.rectangle([cx - 3 + cloak_shift, torso_top + 2, cx + 3 + cloak_shift, foot_bottom - 2], fill=(196, 52, 62, 255))
            c_draw.rectangle([cx - 3, torso_top - 1, cx + 3, torso_top + 1], fill=(235, 192, 68, 255))

    raw_sheets_dir.mkdir(parents=True, exist_ok=True)
    body_img.save(raw_sheets_dir / "body_sheet.png")
    armor_img.save(raw_sheets_dir / "armor_sheet.png")
    cloak_img.save(raw_sheets_dir / "cloak_sheet.png")


def _generate_socket_sprites(raw_sprites_dir: Path) -> None:
    raw_sprites_dir.mkdir(parents=True, exist_ok=True)

    # 1. Iron Sword (26x11, pointed along +X, grip at x=5, y=5)
    sword = Image.new("RGBA", (26, 11), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sword)
    # Dark outline + hilt + gold crossguard + bright blade
    sd.rectangle([0, 3, 2, 7], fill=(214, 170, 58, 255), outline=(24, 22, 32, 255))  # pommel
    sd.rectangle([2, 4, 6, 6], fill=(92, 60, 40, 255))  # grip
    sd.rectangle([6, 0, 8, 10], fill=(232, 188, 66, 255), outline=(24, 22, 32, 255))  # crossguard
    sd.rectangle([9, 3, 23, 7], fill=(208, 220, 236, 255), outline=(24, 22, 32, 255))  # blade
    sd.line([9, 4, 22, 4], fill=(242, 248, 255, 255))  # specular edge
    sd.polygon([(23, 3), (25, 5), (23, 7)], fill=(236, 244, 252, 255))  # tip
    sword.save(raw_sprites_dir / "sword.png")

    # 2. Crimson Battle Axe (26x15, pointed along +X, grip at x=5, y=7)
    axe = Image.new("RGBA", (26, 15), (0, 0, 0, 0))
    ad = ImageDraw.Draw(axe)
    ad.rectangle([0, 6, 2, 8], fill=(168, 176, 192, 255), outline=(24, 22, 32, 255))  # pommel
    ad.rectangle([2, 6, 21, 8], fill=(108, 68, 42, 255), outline=(24, 22, 32, 255))  # haft
    # Double crescent steel & crimson blade head
    ad.polygon(
        [(15, 3), (24, 0), (25, 7), (24, 14), (15, 11), (17, 7)],
        fill=(188, 198, 214, 255),
        outline=(24, 22, 32, 255),
    )
    ad.polygon([(19, 2), (23, 1), (24, 7), (23, 13), (19, 12)], fill=(214, 62, 68, 255))
    axe.save(raw_sprites_dir / "axe.png")

    # 3. Heater Kite Shield (14x16, grip at center x=7, y=8)
    shield = Image.new("RGBA", (14, 16), (0, 0, 0, 0))
    shd = ImageDraw.Draw(shield)
    shd.polygon(
        [(0, 0), (13, 0), (13, 9), (7, 15), (6, 15), (0, 9)],
        fill=(178, 192, 212, 255),
        outline=(24, 22, 32, 255),
    )
    shd.polygon([(2, 2), (11, 2), (11, 8), (7, 13), (6, 13), (2, 8)], fill=(48, 96, 178, 255))
    shd.rectangle([5, 5, 8, 8], fill=(238, 194, 66, 255), outline=(24, 22, 32, 255))
    shield.save(raw_sprites_dir / "shield.png")

    # 4. Plumed Greathelm (14x16, attached to `helm_crest` socket at bottom-center neck x=7, y=12)
    helm = Image.new("RGBA", (14, 16), (0, 0, 0, 0))
    hd = ImageDraw.Draw(helm)
    # Crimson & gold plume crest at top
    hd.polygon([(4, 4), (7, 0), (11, 2), (9, 5)], fill=(224, 52, 64, 255), outline=(24, 22, 32, 255))
    # Steel dome + face plate
    hd.rectangle([1, 4, 12, 14], fill=(184, 198, 216, 255), outline=(24, 22, 32, 255))
    hd.rectangle([2, 8, 11, 10], fill=(24, 26, 36, 255))  # visor slit
    hd.rectangle([1, 11, 12, 12], fill=(230, 186, 60, 255))  # gold trim
    helm.save(raw_sprites_dir / "helm.png")


def _paint_socket_markers(sockets_tpl_path: Path) -> None:
    """Paints unique single-pixel RGB markers into each (direction, frame) cell."""
    w = COLS * CELL_W
    h = len(DIRECTIONS) * CELL_H
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()

    # Palette from `iso-4way` preset:
    c_main_a = (0xFF, 0x00, 0xFF, 0xFF)
    c_main_t = (0x00, 0xFF, 0xFF, 0xFF)
    c_off_a = (0x00, 0xFF, 0x00, 0xFF)
    c_off_t = (0xFF, 0xFF, 0x00, 0xFF)
    c_helm_a = (0xFF, 0x80, 0x00, 0xFF)
    c_muzzle_a = (0xFF, 0x00, 0x00, 0xFF)

    def plot(cx0: int, cy0: int, lx: int, ly: int, rgba: Tuple[int, int, int, int]) -> None:
        lx_c = max(0, min(CELL_W - 1, int(round(lx))))
        ly_c = max(0, min(CELL_H - 1, int(round(ly))))
        px[cx0 + lx_c, cy0 + ly_c] = rgba

    for r_idx, dir_name in enumerate(DIRECTIONS):
        facing_right = dir_name in ("SE", "NE")
        hand_side = 1 if facing_right else -1
        for col in range(COLS):
            cx0 = col * CELL_W
            cy0 = r_idx * CELL_H
            dx, dy, is_action = _pose_params(r_idx, col)

            cx = FOOT_X + dx
            torso_top = (FOOT_Y - 1) - 9 - 12 + dy

            # Helm socket on head center
            plot(cx0, cy0, cx, torso_top - 3, c_helm_a)

            # Main hand position + swing angle (in image coords, +Y down)
            if not is_action:
                # Gentle idle weapon ready angle
                mh_x = cx + hand_side * 7
                mh_y = torso_top + 7 + (1 if col in (1, 2) else 0)
                angle_gl_deg = 32.0 if facing_right else 148.0
                if col in (1, 2):
                    angle_gl_deg += 4.0 * hand_side
            else:
                # Dramatic cleave arc over cols 4..7
                f = col - 4
                mh_x = cx + hand_side * [6, 8, 10, 7][f]
                mh_y = torso_top + [2, 5, 9, 8][f]
                angles_right = [105.0, 45.0, -35.0, -15.0]
                angle_gl_deg = angles_right[f] if facing_right else (180.0 - angles_right[f])

            rad = math.radians(angle_gl_deg)
            tip_dist = 10.0
            mt_x = mh_x + math.cos(rad) * tip_dist
            mt_y = mh_y - math.sin(rad) * tip_dist  # image Y down

            # Ensure anchor and tip never land on the exact same pixel
            if int(round(mt_x)) == int(round(mh_x)) and int(round(mt_y)) == int(round(mh_y)):
                mt_x = mh_x + 4

            plot(cx0, cy0, mh_x, mh_y, c_main_a)
            plot(cx0, cy0, mt_x, mt_y, c_main_t)

            # Muzzle/slash FX socket sits further along the weapon blade ray
            fx_dist = 16.0 if is_action else 13.0
            fx_x = mh_x + math.cos(rad) * fx_dist
            fx_y = mh_y - math.sin(rad) * fx_dist
            plot(cx0, cy0, fx_x, fx_y, c_muzzle_a)

            # Off hand shield socket on opposite side (tip to +X gives rot=0 deg so shield stays upright)
            oh_x = cx - hand_side * (8 if not is_action else 9)
            oh_y = torso_top + (7 if not is_action else 5)
            plot(cx0, cy0, oh_x, oh_y, c_off_a)
            plot(cx0, cy0, oh_x + 4, oh_y, c_off_t)

    img.save(sockets_tpl_path)


def main() -> int:
    # 1. Scaffold rig project cleanly via `sprite_pack.py init-rig`
    _run_pack(
        [
            "init-rig",
            "--preset",
            "iso-4way",
            "--cell",
            f"{CELL_W}x{CELL_H}",
            "--cols",
            str(COLS),
            "--rig-id",
            RIG_ID,
            "--out",
            str(ASSETS_DIR),
        ]
    )

    # 2. Customize clip events slightly in rig_config.json (add hit_window event on frame 2 of action)
    rig_cfg_path = ASSETS_DIR / "rig_config.json"
    rig_cfg = json.loads(rig_cfg_path.read_text(encoding="utf-8"))
    rig_cfg["clips"]["action"]["events"] = [
        {"frame": 0, "event": "action_start"},
        {"frame": 2, "event": "hit_window"},
    ]
    rig_cfg_path.write_text(json.dumps(rig_cfg, indent=2) + "\n", encoding="utf-8")

    # 3. Generate procedural crisp pixel-art synced sheets, socket sprites & RGB markers
    _generate_synced_sheets(ASSETS_DIR / "raw" / "sheets")
    _generate_socket_sprites(ASSETS_DIR / "raw" / "sprites")
    _paint_socket_markers(ASSETS_DIR / f"{RIG_ID}_sockets_template.png")

    # 4. Equip all visuals through `sprite_pack.py equip`
    recipe = str(ASSETS_DIR / "sprite_pack.json")
    raw_sheets = ASSETS_DIR / "raw" / "sheets"
    raw_sprites = ASSETS_DIR / "raw" / "sprites"

    sheet_assets = [
        ("body_sheet.png", "body_base", "body"),
        ("armor_sheet.png", "steel_armor", "armor"),
        ("cloak_sheet.png", "crimson_cloak", "back_cloak"),
    ]
    for filename, visual_id, layer in sheet_assets:
        _run_pack(
            [
                "equip",
                str(raw_sheets / filename),
                "--recipe",
                recipe,
                "--visual-id",
                visual_id,
                "--layer",
                layer,
                "--kind",
                "synced_sheet",
                "--mode",
                "grid",
            ]
        )

    sprite_assets = [
        ("helm.png", "plumed_helm", "helm", "helm_crest", "7,12"),
        ("sword.png", "iron_sword", "main_hand", "main_hand", "5,5"),
        ("axe.png", "battle_axe", "main_hand", "main_hand", "5,7"),
        ("shield.png", "kite_shield", "off_hand", "off_hand", "7,8"),
    ]
    for filename, visual_id, layer, socket_name, grip in sprite_assets:
        _run_pack(
            [
                "equip",
                str(raw_sprites / filename),
                "--recipe",
                recipe,
                "--visual-id",
                visual_id,
                "--layer",
                layer,
                "--kind",
                "socket_sprite",
                "--socket",
                socket_name,
                "--mode",
                "single",
                "--grip-px",
                grip,
            ]
        )

    # 5. Deterministic full rebuild
    _run_pack(["build", recipe])
    print("Demo composite assets packed successfully.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
