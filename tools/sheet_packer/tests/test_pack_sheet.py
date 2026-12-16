"""Unit tests for tools/sheet_packer/pack_sheet.py and age_cli atlas-convert interop."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from PIL import Image

PACKER_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = PACKER_ROOT.parents[1]
PACKER_SCRIPT = PACKER_ROOT / "pack_sheet.py"
AGE_TOOL = REPO_ROOT / "tools" / "age_cli" / "age_tool.py"

if str(PACKER_ROOT) not in sys.path:
    sys.path.insert(0, str(PACKER_ROOT))

from pack_sheet import pack_from_config, pack_sheet  # noqa: E402


class SheetPackerTests(unittest.TestCase):
    def test_floodfill_preserves_interior_whites_and_anchors_bottom_vs_center(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            raw_path = root / "raw.png"
            # 2 cols x 2 rows, each 16x16 white-background cell with enclosed 6x8 dark box + white eye
            raw = Image.new("RGBA", (32, 32), (255, 255, 255, 255))
            for cy in range(2):
                for cx in range(2):
                    bx = cx * 16 + 5
                    by = cy * 16 + 2
                    for y in range(by, by + 8):
                        for x in range(bx, bx + 6):
                            raw.putpixel((x, y), (20, 20, 40, 255))
                    # Pure white eye highlight strictly enclosed inside dark border
                    raw.putpixel((bx + 2, by + 2), (255, 255, 255, 255))
            raw.save(raw_path)

            bottom_png = root / "bottom.png"
            bottom_json = root / "bottom.json"
            manifest = pack_sheet(
                input_path=raw_path,
                cols=2,
                rows=2,
                cell_w=16,
                cell_h=16,
                out_png=bottom_png,
                out_json=bottom_json,
                anchor="bottom",
                floodfill_bg=True,
                bg_threshold=242,
            )

            out_img = Image.open(bottom_png).convert("RGBA")
            self.assertEqual(out_img.size, (32, 32))
            # Exterior corner stripped to transparent (12x16 centered horizontally => x=0..1 empty)
            self.assertEqual(out_img.getpixel((0, 0))[3], 0)
            # Bottom row of first 16x16 cell has opaque sprite pixels (bottom-anchored)
            bottom_row_alpha = [out_img.getpixel((x, 15))[3] for x in range(16)]
            self.assertTrue(any(a > 0 for a in bottom_row_alpha))
            # Interior white eye pixel preserved
            whites = [
                (x, y)
                for y in range(16)
                for x in range(16)
                if out_img.getpixel((x, y)) == (255, 255, 255, 255)
            ]
            self.assertTrue(whites, "Interior white pixel was unexpectedly stripped")

            # Verify bottom-left OpenGL UVs: row 0 -> V in [0.5, 1.0], row 1 -> V in [0.0, 0.5]
            self.assertEqual(manifest["origin"], "bottom-left")
            self.assertAlmostEqual(manifest["clips"]["row_0"]["frames"][0]["uv_min"][1], 0.5)
            self.assertAlmostEqual(manifest["clips"]["row_0"]["frames"][0]["uv_max"][1], 1.0)
            self.assertAlmostEqual(manifest["clips"]["row_1"]["frames"][0]["uv_min"][1], 0.0)
            self.assertAlmostEqual(manifest["clips"]["row_1"]["frames"][0]["uv_max"][1], 0.5)

            # Center anchor leaves equal top/bottom transparent padding when aspect fits inside square
            tall_raw = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
            for y in range(2, 6):
                for x in range(2, 10):
                    tall_raw.putpixel((x, y), (100, 180, 220, 255))
            tall_path = root / "tall.png"
            tall_raw.save(tall_path)
            center_png = root / "center.png"
            pack_sheet(
                input_path=tall_path,
                cols=1,
                rows=1,
                cell_w=16,
                cell_h=16,
                out_png=center_png,
                anchor="center",
                floodfill_bg=False,
            )
            cimg = Image.open(center_png).convert("RGBA")
            self.assertEqual(cimg.getpixel((8, 0))[3], 0)
            self.assertEqual(cimg.getpixel((8, 15))[3], 0)
            self.assertGreater(cimg.getpixel((8, 8))[3], 0)

    def test_batch_config_and_age_cli_atlas_convert_interop(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            raw = Image.new("RGBA", (32, 32), (255, 255, 255, 255))
            for y in range(4, 12):
                for x in range(4, 12):
                    raw.putpixel((x, y), (200, 80, 40, 255))
            for y in range(20, 28):
                for x in range(20, 28):
                    raw.putpixel((x, y), (40, 120, 220, 255))
            raw.save(root / "hero.png")

            cfg_path = root / "pack.json"
            cfg_path.write_text(
                json.dumps(
                    {
                        "sheets": [
                            {
                                "input": "hero.png",
                                "cols": 2,
                                "rows": 2,
                                "cell_w": 16,
                                "cell_h": 16,
                                "anchor": "bottom",
                                "floodfill_bg": True,
                                "out_png": "packed/hero_sheet.png",
                                "out_json": "packed/hero_sheet.json",
                                "texture_path": "assets/packed/hero_sheet.png",
                                "default_clip": "idle",
                                "clips": {
                                    "idle": {"row": 0, "frame_count": 2, "fps": 6.0, "loop": True},
                                    "attack": {
                                        "row": 1,
                                        "frame_count": 2,
                                        "fps": 10.0,
                                        "loop": False,
                                        "next_clip": "idle",
                                        "events": {"1": "hit_window"},
                                    },
                                },
                            }
                        ]
                    }
                ),
                encoding="utf-8",
            )

            manifests = pack_from_config(cfg_path)
            self.assertEqual(len(manifests), 1)
            out_json = root / "packed/hero_sheet.json"
            self.assertTrue(out_json.exists())

            proc = subprocess.run(
                [
                    sys.executable,
                    str(AGE_TOOL),
                    "atlas-convert",
                    str(out_json),
                    "--format",
                    "scene",
                    "--standalone",
                    "--tag",
                    "Hero",
                ],
                cwd=str(REPO_ROOT),
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("e0.tex=assets/packed/hero_sheet.png", proc.stdout)
            self.assertIn("e0.cur_clip=idle", proc.stdout)
            self.assertIn("e0.c0.f1.ev=hit_window", proc.stdout)
            self.assertIn("e0.c0.next=idle", proc.stdout)


if __name__ == "__main__":
    unittest.main()
