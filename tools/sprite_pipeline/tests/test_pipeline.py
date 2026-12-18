"""Unit tests for the developer-first sprite_pipeline CLI & modules."""

from __future__ import annotations

import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from PIL import Image, ImageDraw

PIPELINE_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = PIPELINE_DIR.parents[1]
SCRIPT_PATH = PIPELINE_DIR / "sprite_pack.py"

if str(PIPELINE_DIR) not in sys.path:
    sys.path.insert(0, str(PIPELINE_DIR))

from pipeline.presets import init_rig_project  # noqa: E402
from pipeline.recipe import build_recipe, equip_asset  # noqa: E402
from pipeline.slicer import normalize_sheet, normalize_single, render_preview  # noqa: E402
from pipeline.sockets import extract_sockets  # noqa: E402


class SpritePipelineTest(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_init_rig_presets_template_and_legend(self) -> None:
        proj = self.root / "hero_proj"
        created = init_rig_project("iso-4way", (48, 48), 8, proj, rig_id="hero_iso")
        self.assertTrue(created["rig_config"].exists())
        self.assertTrue(created["recipe"].exists())
        self.assertTrue(created["sockets_template"].exists())
        self.assertTrue(created["sockets_legend"].exists())

        with Image.open(created["sockets_template"]) as tpl:
            self.assertEqual(tpl.size, (8 * 48, 4 * 48))

        rig = json.loads(created["rig_config"].read_text(encoding="utf-8"))
        self.assertEqual(rig["directions"], ["SE", "SW", "NW", "NE"])
        self.assertEqual(rig["foot_pivot_px"], [24, 42])

    def test_preview_and_messy_scattered_islands_with_chroma_bg(self) -> None:
        proj = self.root / "scattered"
        created = init_rig_project("sidescroll-2way", (32, 32), 2, proj, rig_id="runner")
        rig = json.loads(created["rig_config"].read_text(encoding="utf-8"))

        # Construct a messy irregular canvas with #FF00FF chroma background and interior highlight
        raw = Image.new("RGBA", (120, 90), (255, 0, 255, 255))
        draw = ImageDraw.Draw(raw)
        # Row 0 (R): two frames, one with a detached pixel gap of 2px and an interior bright pixel
        draw.rectangle([6, 8, 17, 26], fill=(40, 120, 200, 255))
        draw.point((10, 14), fill=(255, 255, 255, 255))  # Interior white highlight preserved
        draw.rectangle([19, 10, 21, 14], fill=(220, 220, 50, 255))  # Detached accessory gap=1px
        draw.rectangle([50, 10, 62, 26], fill=(40, 140, 210, 255))

        # Row 1 (L): staggered horizontally so column gutters overlap -> forces 'islands'
        draw.rectangle([22, 48, 34, 70], fill=(200, 80, 40, 255))
        draw.rectangle([68, 46, 80, 68], fill=(210, 90, 50, 255))

        raw_path = self.root / "messy.png"
        raw.save(raw_path)

        prev_path = self.root / "preview.png"
        report = render_preview(
            raw_path, rig, prev_path, mode="auto", remove_bg_mode="auto", merge_gap_px=2
        )
        self.assertTrue(prev_path.exists())
        self.assertEqual(report["mode"], "islands")
        self.assertEqual(report["detected_bg"], "#FF00FF")
        self.assertEqual(report["detected_frames"], 4)

        norm_path = self.root / "clean.png"
        onion_path = self.root / "onion.png"
        meta = normalize_sheet(
            raw_path,
            rig,
            norm_path,
            mode="islands",
            remove_bg_mode="auto",
            merge_gap_px=2,
            verify_out=onion_path,
        )
        self.assertEqual(meta["frames_placed"], 4)
        self.assertTrue(onion_path.exists())

        with Image.open(norm_path) as clean:
            self.assertEqual(clean.size, (64, 64))
            # Corners of normalized sheet should be transparent, not magenta
            self.assertEqual(clean.getpixel((0, 0))[3], 0)
            # Feet should sit on foot_pivot_px.y - 1 = 27
            foot_y = rig["foot_pivot_px"][1]
            col0_alpha = [clean.getpixel((x, foot_y - 1))[3] for x in range(32)]
            self.assertTrue(any(a > 0 for a in col0_alpha))

    def test_loosely_padded_grid_and_static_grip_marker(self) -> None:
        proj = self.root / "grid_proj"
        created = init_rig_project("sidescroll-2way", (24, 24), 2, proj, rig_id="tiny")
        rig = json.loads(created["rig_config"].read_text(encoding="utf-8"))

        # Grid with margin=4 and gutter=4, cells 24x24 -> w = 8 + 48 + 4 = 60, h = 60
        grid_img = Image.new("RGBA", (60, 60), (0, 0, 0, 0))
        d = ImageDraw.Draw(grid_img)
        d.rectangle([6, 6, 15, 20], fill=(100, 200, 100, 255))
        d.rectangle([34, 6, 43, 20], fill=(120, 220, 120, 255))
        d.rectangle([6, 34, 15, 48], fill=(100, 100, 200, 255))
        d.rectangle([34, 34, 43, 48], fill=(120, 120, 220, 255))
        grid_path = self.root / "padded.png"
        grid_img.save(grid_path)

        norm_path = self.root / "grid_clean.png"
        meta = normalize_sheet(grid_path, rig, norm_path, mode="grid", margin=4, gutter=4)
        self.assertEqual(meta["frames_placed"], 4)

        # Static weapon sprite with explicit single-pixel magenta grip marker
        wpn = Image.new("RGBA", (30, 40), (0, 0, 0, 0))
        wd = ImageDraw.Draw(wpn)
        wd.rectangle([10, 8, 13, 30], fill=(180, 180, 200, 255))
        wpn.putpixel((11, 26), (255, 0, 255, 255))  # Single grip pixel
        wpn_path = self.root / "sword.png"
        wpn.save(wpn_path)

        wpn_out = self.root / "sword_clean.png"
        wmeta = normalize_single(wpn_path, wpn_out, extract_grip_marker=True)
        self.assertEqual(wmeta["size_px"], [4, 23])
        # Marker pixel (11, 26) should have been cleared to transparent in output
        with Image.open(wpn_out) as trimmed:
            self.assertEqual(trimmed.getpixel((1, 18))[3], 0)
        self.assertAlmostEqual(wmeta["pivot_norm"][0], 1.0 / 4.0, places=4)
        self.assertAlmostEqual(wmeta["pivot_norm"][1], 1.0 - (18.0 / 23.0), places=4)

    def test_socket_extraction_angle_and_duplicate_marker_error(self) -> None:
        proj = self.root / "sock_proj"
        created = init_rig_project("custom", (32, 32), 2, proj, rig_id="bot")
        rig = json.loads(created["rig_config"].read_text(encoding="utf-8"))

        sock_img = Image.new("RGBA", (64, 32), (0, 0, 0, 0))
        # Place anchor #FF00FF at (10, 20) and tip #00FFFF straight UP at (10, 10) -> +90 deg CCW
        sock_img.putpixel((10, 20), (255, 0, 255, 255))
        sock_img.putpixel((10, 10), (0, 255, 255, 255))
        sock_path = self.root / "sockets.png"
        sock_img.save(sock_path)

        out_json = self.root / "bot.sockets.json"
        data = extract_sockets(rig, sock_path, out_json)
        pose = data["poses"]["idle"]["default"]["0"]["attach_a"]
        self.assertAlmostEqual(pose["rot"], 90.0, delta=0.5)
        self.assertTrue(pose["visible"])

        # Duplicate anchor pixel in same cell must fail loudly
        sock_img.putpixel((25, 20), (255, 0, 255, 255))
        sock_img.save(sock_path)
        with self.assertRaises(ValueError):
            extract_sockets(rig, sock_path, out_json)

    def test_equip_and_incremental_build_via_cli(self) -> None:
        proj = self.root / "game_hero"
        init_rig_project("sidescroll-2way", (24, 24), 4, proj, rig_id="knight")

        # Synthesize 4x2 body sheet
        body = Image.new("RGBA", (96, 48), (0, 0, 0, 0))
        bd = ImageDraw.Draw(body)
        for r in range(2):
            for c in range(4):
                x0 = c * 24 + 6
                y0 = r * 24 + 4
                bd.rectangle([x0, y0, x0 + 10, y0 + 16], fill=(120 + c * 20, 140, 180, 255))
        body_path = self.root / "raw_knight.png"
        body.save(body_path)

        sword = Image.new("RGBA", (12, 24), (0, 0, 0, 0))
        ImageDraw.Draw(sword).rectangle([4, 2, 7, 20], fill=(220, 220, 240, 255))
        sword_path = self.root / "raw_sword.png"
        sword.save(sword_path)

        recipe = proj / "sprite_pack.json"
        equip_asset(body_path, recipe, "knight_body", "body", "synced_sheet", palette_id=1)
        equip_asset(
            sword_path,
            recipe,
            "silver_sword",
            "weapon",
            "socket_sprite",
            socket="hand",
            mode="single",
            grip_px="5,18",
        )

        # Verify CLI --help works and build --incremental hits cache
        help_res = subprocess.run(
            [sys.executable, str(SCRIPT_PATH), "equip", "--help"],
            capture_output=True,
            text=True,
            check=True,
        )
        self.assertIn("--visual-id", help_res.stdout)

        summary = build_recipe(recipe, incremental=True)
        self.assertEqual(summary["assets_total"], 2)
        self.assertEqual(summary["assets_cached"], 2)
        self.assertTrue((proj / "packed" / "AssetIds.h").exists())


if __name__ == "__main__":
    unittest.main()
