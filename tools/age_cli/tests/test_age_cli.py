"""End-to-end unit tests for tools/age_cli."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CLI_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = CLI_ROOT.parents[1]
CLI_SCRIPT = CLI_ROOT / "age_tool.py"

if str(CLI_ROOT) not in sys.path:
    sys.path.insert(0, str(CLI_ROOT))

from age_cli.atlas_convert import convert_atlas_file, pixel_rect_to_uv  # noqa: E402
from age_cli.kv_format import get_bool, get_float, get_int, get_string, parse_kv_string  # noqa: E402
from age_cli.tilemap_inspect import (  # noqa: E402
    FLAG_ONE_WAY,
    FLAG_SOLID,
    FLAG_TRIGGER,
    inspect_tilemap_source,
)


def _run_cli(*args: str, cwd: Path = REPO_ROOT) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(CLI_SCRIPT), *args],
        cwd=str(cwd),
        capture_output=True,
        text=True,
        check=False,
    )


class AtlasConvertTests(unittest.TestCase):
    def test_top_left_pixel_rect_to_opengl_uv_with_half_texel_inset(self) -> None:
        uv_min, uv_max = pixel_rect_to_uv(
            64, 32, 64, 32, image_width=256, image_height=128, origin="top-left", half_texel_inset=False
        )
        self.assertAlmostEqual(uv_min[0], 0.25)
        self.assertAlmostEqual(uv_max[0], 0.50)
        self.assertAlmostEqual(uv_min[1], 0.50)
        self.assertAlmostEqual(uv_max[1], 0.75)

        inset_min, inset_max = pixel_rect_to_uv(
            64, 32, 64, 32, image_width=256, image_height=128, origin="top-left", half_texel_inset=True
        )
        self.assertAlmostEqual(inset_min[0], 0.25 + 0.5 / 256.0)
        self.assertAlmostEqual(inset_max[0], 0.50 - 0.5 / 256.0)
        self.assertAlmostEqual(inset_min[1], 0.50 + 0.5 / 128.0)
        self.assertAlmostEqual(inset_max[1], 0.75 - 0.5 / 128.0)

    def test_scene_standalone_and_cpp_formats(self) -> None:
        manifest = {
            "texture": "assets/hero.png",
            "image_width": 256,
            "image_height": 128,
            "origin": "top-left",
            "sprite_size": [48, 48],
            "pivot": [0.5, 0.25],
            "default_clip": "idle",
            "clips": {
                "idle": {"fps": 6.0, "loop": True, "row": 0, "total_rows": 2, "frame_count": 4},
                "attack": {
                    "fps": 12.0,
                    "loop": False,
                    "next_clip": "idle",
                    "frames": [
                        {"x": 0, "y": 64, "w": 64, "h": 64, "duration": 0.08},
                        {
                            "x": 64,
                            "y": 64,
                            "w": 64,
                            "h": 64,
                            "duration": 0.06,
                            "event_name": "hit_window",
                        },
                    ],
                },
            },
        }
        with tempfile.TemporaryDirectory() as tmp:
            mpath = Path(tmp) / "hero.json"
            mpath.write_text(json.dumps(manifest), encoding="utf-8")

            scene_text = convert_atlas_file(
                mpath, fmt="scene", entity_index=0, standalone=True, tag="Hero"
            )
            kv = parse_kv_string(scene_text)
            self.assertEqual(get_int(kv, "count"), 1)
            self.assertEqual(get_string(kv, "e0.tag"), "Hero")
            self.assertEqual(get_int(kv, "e0.parent"), -1)
            self.assertTrue(get_bool(kv, "e0.has_tf"))
            self.assertTrue(get_bool(kv, "e0.has_sp"))
            self.assertEqual(get_string(kv, "e0.cur_clip"), "idle")
            self.assertEqual(get_int(kv, "e0.clip_count"), 2)
            # Sorted order: c0=attack, c1=idle
            self.assertEqual(get_string(kv, "e0.c0.name"), "attack")
            self.assertEqual(get_string(kv, "e0.c0.next"), "idle")
            self.assertEqual(get_int(kv, "e0.c0.fcount"), 2)
            self.assertAlmostEqual(get_float(kv, "e0.c0.f1.dur"), 0.06, places=5)
            self.assertEqual(get_string(kv, "e0.c0.f1.ev"), "hit_window")
            self.assertAlmostEqual(get_float(kv, "e0.c0.f0.u0"), 0.0, places=5)
            self.assertAlmostEqual(get_float(kv, "e0.c0.f0.v0"), 0.0, places=5)
            self.assertAlmostEqual(get_float(kv, "e0.c0.f0.u1"), 0.25, places=5)
            self.assertAlmostEqual(get_float(kv, "e0.c0.f0.v1"), 0.5, places=5)
            self.assertEqual(get_string(kv, "e0.c1.name"), "idle")

            cpp_text = convert_atlas_file(mpath, fmt="cpp")
            self.assertIn("engine::ecs::SpriteComponent sprite;", cpp_text)
            self.assertIn("engine::renderer::SpriteAnimation", cpp_text)
            self.assertIn("engine::renderer::SpriteFrame", cpp_text)
            self.assertIn('"hit_window"', cpp_text)


class TilemapInspectTests(unittest.TestCase):
    def test_multilayer_greedy_aabb_and_cli_outputs(self) -> None:
        # 4x3 grid @ 32px:
        # Layer 0 (ground, col=true): 2x2 block of solid tile 1 at bottom-left -> 1 merged rect (64x64)
        #   plus 1 one-way tile (id=2, flags=2) at (3,2) -> 1 rect
        # Layer 1 (decor, col=false): ignored in colliders
        # Layer 2 (triggers, col=true, offset=10,20): two adjacent trigger tiles (id=3, flags=8) -> 1 merged trigger rect
        ground_tiles = [
            1, 1, -1, -1,
            1, 1, -1, -1,
            -1, -1, -1, 2,
        ]
        decor_tiles = [9] * 12
        trigger_tiles = [
            -1, -1, -1, -1,
            -1, 3, 3, -1,
            -1, -1, -1, -1,
        ]
        scene_lines = [
            "count=1",
            "e0.tag=LevelMap",
            "e0.has_tf=true",
            "e0.px=100",
            "e0.py=50",
            "e0.has_tm=true",
            "e0.tm.ox=8",
            "e0.tm.oy=4",
            "e0.tm.w=4",
            "e0.tm.h=3",
            "e0.tm.ts=32",
            "e0.tm.solid=1",
            f"e0.tm.flags=2:{FLAG_ONE_WAY},3:{FLAG_TRIGGER}",
            "e0.tm.lcount=3",
            "e0.tm.l0.name=ground",
            "e0.tm.l0.z=0",
            "e0.tm.l0.vis=true",
            "e0.tm.l0.col=true",
            "e0.tm.l0.tiles=" + ",".join(str(x) for x in ground_tiles),
            "e0.tm.l1.name=decor",
            "e0.tm.l1.z=1",
            "e0.tm.l1.vis=true",
            "e0.tm.l1.col=false",
            "e0.tm.l1.tiles=" + ",".join(str(x) for x in decor_tiles),
            "e0.tm.l2.name=triggers",
            "e0.tm.l2.z=2",
            "e0.tm.l2.vis=false",
            "e0.tm.l2.col=true",
            "e0.tm.l2.ox=10",
            "e0.tm.l2.oy=20",
            "e0.tm.l2.tiles=" + ",".join(str(x) for x in trigger_tiles),
        ]

        with tempfile.TemporaryDirectory() as tmp:
            scene_path = Path(tmp) / "map.scene"
            export_path = Path(tmp) / "colliders.json"
            scene_path.write_text("\n".join(scene_lines) + "\n", encoding="utf-8")

            reports = inspect_tilemap_source(scene_path)
            self.assertEqual(len(reports), 1)
            rep = reports[0]
            self.assertEqual(rep["raw_collidable_cells"], 7)
            self.assertEqual(rep["merged_collider_count"], 3)
            rects = rep["colliders"]

            # Rect 0: 2x2 solid block at origin (108, 54)
            self.assertEqual(rects[0]["x"], 108.0)
            self.assertEqual(rects[0]["y"], 54.0)
            self.assertEqual(rects[0]["width"], 64.0)
            self.assertEqual(rects[0]["height"], 64.0)
            self.assertEqual(rects[0]["flags"], FLAG_SOLID)
            self.assertFalse(rects[0]["is_trigger"])

            # Rect 1: one-way tile at x=3, y=2 => (108 + 96, 54 + 64)
            self.assertEqual(rects[1]["x"], 204.0)
            self.assertEqual(rects[1]["y"], 118.0)
            self.assertEqual(rects[1]["width"], 32.0)
            self.assertEqual(rects[1]["height"], 32.0)
            self.assertEqual(rects[1]["flags"], FLAG_ONE_WAY)
            self.assertFalse(rects[1]["is_trigger"])

            # Rect 2: trigger run of 2 at x=1, y=1 with layer offset (10, 20) => (118 + 32, 74 + 32)
            self.assertEqual(rects[2]["x"], 150.0)
            self.assertEqual(rects[2]["y"], 106.0)
            self.assertEqual(rects[2]["width"], 64.0)
            self.assertEqual(rects[2]["height"], 32.0)
            self.assertEqual(rects[2]["flags"], FLAG_TRIGGER)
            self.assertTrue(rects[2]["is_trigger"])

            proc = _run_cli(
                "tilemap-inspect",
                str(scene_path),
                "--ascii",
                "--export-json",
                str(export_path),
            )
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("...=", proc.stdout)
            self.assertIn("##..", proc.stdout)
            self.assertIn(".TT.", proc.stdout)
            exported = json.loads(export_path.read_text(encoding="utf-8"))
            self.assertEqual(len(exported[0]["colliders"]), 3)


class ScaffoldLuaTests(unittest.TestCase):
    def test_presets_and_overwrite_guard(self) -> None:
        for preset in ("actor", "hierarchy-node", "trigger"):
            proc = _run_cli("scaffold-lua", "--name", "UnitObj", "--preset", preset)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("function on_create()", proc.stdout)
            self.assertIn("function on_update(dt)", proc.stdout)
            self.assertIn("engine.on_self", proc.stdout)
            self.assertIn("engine.emit_up", proc.stdout)
            self.assertNotIn("function on_update(entity_id, dt)", proc.stdout)
            if preset == "actor":
                self.assertIn("engine.play_anim", proc.stdout)
            if preset == "hierarchy-node":
                self.assertIn("engine.emit_down", proc.stdout)

        with tempfile.TemporaryDirectory() as tmp:
            out_lua = Path(tmp) / "player.lua"
            out_lua.write_text("-- existing", encoding="utf-8")

            fail_proc = _run_cli("scaffold-lua", "--name", "Player", "--out", str(out_lua))
            self.assertNotEqual(fail_proc.returncode, 0)
            self.assertEqual(out_lua.read_text(encoding="utf-8"), "-- existing")

            ok_proc = _run_cli(
                "scaffold-lua", "--name", "Player", "--out", str(out_lua), "--force"
            )
            self.assertEqual(ok_proc.returncode, 0, ok_proc.stderr)
            self.assertIn("function on_create()", out_lua.read_text(encoding="utf-8"))


class ValidateTests(unittest.TestCase):
    def test_validate_real_demo_scene(self) -> None:
        proc = _run_cli(
            "validate",
            str(REPO_ROOT / "demos/editor_samples/level1.scene"),
            "--asset-root",
            str(REPO_ROOT),
            "--strict",
        )
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)

    def test_validate_catches_errors_warnings_strict_and_json(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad_lua = root / "bad.lua"
            bad_lua.write_text(
                "function on_update(entity_id, dt)\n"
                "  if engine.find_entity('X') == 0 then end\n"
                "end\n",
                encoding="utf-8",
            )
            warn_scene = root / "warn.scene"
            warn_scene.write_text(
                "\n".join(
                    [
                        "count=1",
                        "e0.tag=AudioObj",
                        "e0.has_sc=true",
                        "e0.script=bad.lua",
                        "e0.has_au=true",
                        "e0.sound=sfx/missing.wav",
                        "e0.has_sp=true",
                        "e0.cur_clip=missing_clip",
                        "e0.clip_count=1",
                        "e0.c0.name=idle",
                        "e0.c0.next=missing_next",
                    ]
                )
                + "\n",
                encoding="utf-8",
            )

            warn_proc = _run_cli("validate", str(warn_scene), "--json")
            self.assertEqual(warn_proc.returncode, 0, warn_proc.stdout)
            report = json.loads(warn_proc.stdout)
            self.assertEqual(report["error_count"], 0)
            self.assertGreaterEqual(report["warning_count"], 5)

            strict_proc = _run_cli("validate", str(warn_scene), "--strict")
            self.assertEqual(strict_proc.returncode, 1)

            bad_scene = root / "bad.scene"
            bad_scene.write_text(
                "\n".join(
                    [
                        "count=2",
                        "e0.parent=1",
                        "e0.has_sp=true",
                        "e0.tex=missing.png",
                        "e0.has_cam=true",
                        "e0.cam.target=5",
                        "e1.parent=0",
                        "e1.has_sc=true",
                        "e1.script=missing.lua",
                        "e1.has_tm=true",
                        "e1.tm.w=2",
                        "e1.tm.h=2",
                        "e1.tm.ts=32",
                        "e1.tm.lcount=1",
                        "e1.tm.l0.tiles=1,2",
                    ]
                )
                + "\n",
                encoding="utf-8",
            )
            manifest = root / "project.age"
            manifest.write_text(
                "name=BrokenGame\nstart_scene=bad.scene\nscene_count=1\nscene_0=bad.scene\n",
                encoding="utf-8",
            )

            err_proc = _run_cli("validate", str(manifest), "--json")
            self.assertEqual(err_proc.returncode, 1)
            err_report = json.loads(err_proc.stdout)
            codes = {d["code"] for d in err_report["diagnostics"]}
            self.assertIn("HIERARCHY_CYCLE", codes)
            self.assertIn("CAMERA_INVALID_TARGET", codes)
            self.assertIn("MISSING_TEXTURE", codes)
            self.assertIn("MISSING_SCRIPT", codes)
            self.assertIn("TILEMAP_LAYER_MISMATCH", codes)


if __name__ == "__main__":
    unittest.main()
