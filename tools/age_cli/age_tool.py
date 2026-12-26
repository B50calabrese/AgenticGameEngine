#!/usr/bin/env python3
"""Developer CLI tooling plugin for AgenticGameEngine."""

import argparse
import json
from pathlib import Path
import sys
from typing import List, Optional

from age_cli.atlas_convert import convert_atlas_file
from age_cli.consumer_check import format_consumer_check_text, run_consumer_check
from age_cli.lua_scaffold import generate_lua_script
from age_cli.map_import import import_map_file
from age_cli.tilemap_inspect import format_inspection_text, inspect_tilemap_source
from age_cli.validator import format_validation_text, run_validation


def _write_or_print(text: str, out_path: Optional[Path]) -> None:
    if out_path is not None:
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(text, encoding="utf-8")
    else:
        sys.stdout.write(text)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="age_tool.py",
        description="Developer CLI tooling plugin for AgenticGameEngine.",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    # 1. atlas-convert
    p_atlas = sub.add_parser(
        "atlas-convert",
        help="Convert a sprite-sheet/atlas JSON manifest into .scene, C++, or UV JSON.",
    )
    p_atlas.add_argument("manifest", type=Path, help="Path to input atlas JSON manifest.")
    p_atlas.add_argument(
        "--format",
        choices=("scene", "cpp", "json"),
        default="scene",
        help="Output format (default: scene).",
    )
    p_atlas.add_argument(
        "--entity-index",
        type=int,
        default=0,
        help="Entity index prefix e<N>. for scene output (default: 0).",
    )
    p_atlas.add_argument(
        "--tag",
        default="Sprite",
        help="Entity tag when --standalone is set (default: Sprite).",
    )
    p_atlas.add_argument(
        "--standalone",
        action="store_true",
        help="Emit count=1, tag, parent=-1, and Transform2DComponent keys for a full .scene file.",
    )
    p_atlas.add_argument(
        "--half-texel-inset",
        action="store_true",
        help="Inset pixel-derived UVs by 0.5 texels to prevent atlas bleeding.",
    )
    p_atlas.add_argument("--out", type=Path, default=None, help="Output file path.")

    # 2. tilemap-inspect
    p_tm = sub.add_parser(
        "tilemap-inspect",
        help="Inspect tilemap grids/layers and preview/export greedy AABB colliders.",
    )
    p_tm.add_argument("input", type=Path, help="Path to .scene or standalone .json tilemap.")
    p_tm.add_argument(
        "--entity-index",
        type=int,
        default=None,
        help="Filter .scene inspection to a specific entity index.",
    )
    p_tm.add_argument(
        "--tag",
        default=None,
        help="Filter .scene inspection to an entity matching this tag.",
    )
    p_tm.add_argument(
        "--ascii",
        action="store_true",
        help="Render ASCII grid preview per layer.",
    )
    p_tm.add_argument(
        "--export-json",
        type=Path,
        default=None,
        help="Export baked colliders and layer stats to a JSON file.",
    )
    p_tm.add_argument(
        "--json",
        action="store_true",
        help="Print full JSON report to stdout.",
    )

    # 3. scaffold-lua
    p_lua = sub.add_parser(
        "scaffold-lua",
        help="Generate a grounded Lua entity script matching LuaState bindings.",
    )
    p_lua.add_argument("--name", required=True, help="Entity or script archetype name.")
    p_lua.add_argument(
        "--preset",
        choices=("actor", "hierarchy-node", "trigger"),
        default="actor",
        help="Script template preset (default: actor).",
    )
    p_lua.add_argument(
        "--clips",
        default="idle,run,attack",
        help="Comma-separated animation clip names for actor preset.",
    )
    p_lua.add_argument(
        "--events",
        default="hit",
        help="Comma-separated custom engine.on_self(...) event names.",
    )
    p_lua.add_argument("--out", type=Path, default=None, help="Output .lua file path.")
    p_lua.add_argument(
        "--force",
        action="store_true",
        help="Overwrite --out if it already exists.",
    )

    # 4. validate
    p_val = sub.add_parser(
        "validate",
        help="Validate .age manifests, .scene files, asset paths, and Lua scripts.",
    )
    p_val.add_argument(
        "target",
        type=Path,
        help="Path to a .age manifest, .scene file, or directory to scan.",
    )
    p_val.add_argument(
        "--asset-root",
        type=Path,
        default=None,
        help="Root directory for resolving relative asset paths.",
    )
    p_val.add_argument(
        "--strict",
        action="store_true",
        help="Exit non-zero if any warnings are reported.",
    )
    p_val.add_argument(
        "--json",
        action="store_true",
        help="Print structured JSON validation diagnostics to stdout.",
    )

    # 5. import-map
    p_map = sub.add_parser(
        "import-map",
        help="Import a Tiled (.tmj) or LDtk (.ldtk) level into an AgenticGameEngine .scene file.",
    )
    p_map.add_argument("input", type=Path, help="Path to input .tmj or .ldtk JSON file.")
    p_map.add_argument(
        "--level",
        default=None,
        help="LDtk level identifier to import (defaults to the first level).",
    )
    p_map.add_argument(
        "--tileset-tex",
        default=None,
        help="Override tileset texture path (sets e0.tm.tex).",
    )
    p_map.add_argument("--out", type=Path, default=None, help="Output .scene file path.")

    # 6. check-consumer
    p_cc = sub.add_parser(
        "check-consumer",
        help="Static anti-footgun linter for downstream consumer C++ sources.",
    )
    p_cc.add_argument(
        "target",
        type=Path,
        help="Path to a consumer C++ source file or directory to scan.",
    )
    p_cc.add_argument(
        "--strict",
        action="store_true",
        help="Exit non-zero if any warnings are reported.",
    )
    p_cc.add_argument(
        "--json",
        action="store_true",
        help="Print structured JSON diagnostics to stdout.",
    )

    return parser


def main(argv: Optional[List[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.command == "atlas-convert":
        try:
            output = convert_atlas_file(
                args.manifest,
                fmt=args.format,
                entity_index=args.entity_index,
                standalone=args.standalone,
                tag=args.tag,
                half_texel_inset=args.half_texel_inset,
            )
        except Exception as exc:
            sys.stderr.write(f"atlas-convert error: {exc}\n")
            return 1
        _write_or_print(output, args.out)
        return 0

    if args.command == "tilemap-inspect":
        try:
            reports = inspect_tilemap_source(
                args.input, entity_index=args.entity_index, tag_filter=args.tag
            )
        except Exception as exc:
            sys.stderr.write(f"tilemap-inspect error: {exc}\n")
            return 1
        if args.export_json is not None:
            _write_or_print(json.dumps(reports, indent=2) + "\n", args.export_json)
        if args.json:
            sys.stdout.write(json.dumps(reports, indent=2) + "\n")
        else:
            sys.stdout.write(format_inspection_text(reports, show_ascii=args.ascii))
        return 0

    if args.command == "scaffold-lua":
        if args.out is not None and args.out.exists() and not args.force:
            sys.stderr.write(
                f"scaffold-lua error: refusing to overwrite existing file '{args.out}' (use --force)\n"
            )
            return 1
        script_text = generate_lua_script(
            name=args.name,
            preset=args.preset,
            clips_csv=args.clips,
            events_csv=args.events,
        )
        _write_or_print(script_text, args.out)
        return 0

    if args.command == "validate":
        report = run_validation(args.target, asset_root=args.asset_root)
        if args.json:
            sys.stdout.write(json.dumps(report, indent=2) + "\n")
        else:
            sys.stdout.write(format_validation_text(report))
        if report["error_count"] > 0:
            return 1
        if args.strict and report["warning_count"] > 0:
            return 1
        return 0

    if args.command == "import-map":
        try:
            scene_text = import_map_file(
                args.input,
                level_name=args.level,
                tileset_tex_override=args.tileset_tex,
            )
        except Exception as exc:
            sys.stderr.write(f"import-map error: {exc}\n")
            return 1
        _write_or_print(scene_text, args.out)
        return 0

    if args.command == "check-consumer":
        report = run_consumer_check(args.target)
        if args.json:
            sys.stdout.write(json.dumps(report, indent=2) + "\n")
        else:
            sys.stdout.write(format_consumer_check_text(report))
        if report["error_count"] > 0:
            return 1
        if args.strict and report["warning_count"] > 0:
            return 1
        return 0

    return 1


if __name__ == "__main__":
    sys.exit(main())
