#!/usr/bin/env python3
"""Unified developer-first sprite normalization, socket extraction, and atlas packing CLI."""

from __future__ import annotations

import argparse
import glob
import json
from pathlib import Path
import sys
from typing import List, Optional, Tuple

try:
    from PIL import Image  # noqa: F401
except ImportError:
    sys.stderr.write(
        "Error: Pillow is required for sprite_pack.py.\n"
        "Install with: pip install -r tools/sprite_pipeline/requirements.txt\n"
    )
    sys.exit(2)

from pipeline.packer import PackInputItem, pack_atlas, write_asset_ids_header
from pipeline.presets import PRESET_DEFINITIONS, init_rig_project, parse_cell_size
from pipeline.recipe import build_recipe, equip_asset
from pipeline.slicer import normalize_sheet, normalize_single, render_preview
from pipeline.sockets import extract_sockets


def _parse_xy(spec: Optional[str]) -> Optional[Tuple[int, int]]:
    if not spec:
        return None
    parts = spec.split(",")
    if len(parts) != 2:
        raise ValueError(f"Expected X,Y coordinates, got '{spec}'")
    return int(parts[0].strip()), int(parts[1].strip())


def _cmd_init_rig(args: argparse.Namespace) -> int:
    cell_size = parse_cell_size(args.cell)
    created = init_rig_project(
        preset=args.preset,
        cell_size=cell_size,
        cols=args.cols,
        out_dir=Path(args.out),
        rig_id=args.rig_id or "",
    )
    print(f"Scaffolded composite rig project in: {args.out}")
    for key, p in created.items():
        print(f"  {key}: {p}")
    print("Next step: paint sockets on *_sockets_template.png using *_sockets_legend.png, or preview/equip raw art.")
    return 0


def _cmd_preview(args: argparse.Namespace) -> int:
    rig_cfg = json.loads(Path(args.rig_config).read_text(encoding="utf-8"))
    report = render_preview(
        raw_path=Path(args.raw_png),
        rig_cfg=rig_cfg,
        out_path=Path(args.out),
        mode=args.mode,
        remove_bg_mode=args.remove_bg,
        bg_tolerance=args.bg_tolerance,
        alpha_cutoff=args.alpha_cutoff,
        merge_gap_px=args.merge_gap_px,
        cols=args.cols,
        rows=args.rows,
        margin=args.margin,
        gutter=args.gutter,
        grip_px=_parse_xy(args.grip_px),
    )
    print(f"Preview written to: {args.out}")
    print(f"  Detected mode: {report['mode']} ({report['mode_reason']})")
    if report.get("detected_bg"):
        print(f"  Background detected: {report['detected_bg']}")
    if "detected_frames" in report:
        print(
            f"  Frames detected: {report['detected_frames']} across {report['detected_rows']} rows "
            f"(rig expects {report['expected_grid']})"
        )
        if report.get("oversized_frames", 0) > 0:
            print(f"  Warning: {report['oversized_frames']} frame(s) exceed frame_size_px")
    if report.get("suggestions"):
        print(f"  Suggested flags: {' '.join(report['suggestions'])}")
    return 0


def _cmd_normalize(args: argparse.Namespace) -> int:
    rig_cfg = json.loads(Path(args.rig_config).read_text(encoding="utf-8"))
    out_meta = Path(args.out_meta) if args.out_meta else Path(args.out).with_suffix(".meta.json")
    if args.mode == "single":
        meta = normalize_single(
            raw_path=Path(args.raw_png),
            out_path=Path(args.out),
            remove_bg_mode=args.remove_bg,
            bg_tolerance=args.bg_tolerance,
            alpha_cutoff=args.alpha_cutoff,
            grip_px=_parse_xy(args.grip_px),
            extract_grip_marker=args.extract_grip_marker,
            out_meta=out_meta,
        )
        print(f"Normalized static sprite -> {args.out} ({meta['size_px'][0]}x{meta['size_px'][1]})")
    else:
        meta = normalize_sheet(
            raw_path=Path(args.raw_png),
            rig_cfg=rig_cfg,
            out_path=Path(args.out),
            mode=args.mode,
            remove_bg_mode=args.remove_bg,
            bg_tolerance=args.bg_tolerance,
            alpha_cutoff=args.alpha_cutoff,
            merge_gap_px=args.merge_gap_px,
            cols=args.cols,
            rows=args.rows,
            margin=args.margin,
            gutter=args.gutter,
            fit_mode=args.fit,
            verify_out=Path(args.verify_out) if args.verify_out else None,
            out_meta=out_meta,
        )
        print(
            f"Normalized sheet ({meta['mode']}) -> {args.out} "
            f"({meta['frames_placed']} frames, {meta['clipped_frames']} clipped)"
        )
        for warn in meta.get("warnings", []):
            print(f"  Warning: {warn}")
    return 0


def _expand_inputs(raw_inputs: List[str]) -> List[Path]:
    resolved: List[Path] = []
    for entry in raw_inputs:
        p = Path(entry)
        if p.is_dir():
            resolved.extend(sorted(p.rglob("*.png")))
        elif any(ch in entry for ch in "*?["):
            resolved.extend(sorted(Path(m) for m in glob.glob(entry)))
        else:
            resolved.append(p)
    return [p for p in resolved if p.exists() and p.is_file()]


def _cmd_pack(args: argparse.Namespace) -> int:
    rig_cfg = json.loads(Path(args.rig_config).read_text(encoding="utf-8"))
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    atlas_name = args.atlas_name or f"{rig_cfg['rig_id']}_atlas"

    sockets_out = out_dir / f"{rig_cfg['rig_id']}.sockets.json"
    sockets_img = Path(args.sockets_img) if args.sockets_img else None
    extract_sockets(rig_cfg, sockets_img, sockets_out)

    png_files = _expand_inputs(args.inputs)
    cell_w, cell_h = int(rig_cfg["frame_size_px"][0]), int(rig_cfg["frame_size_px"][1])
    foot_x, foot_y = int(rig_cfg["foot_pivot_px"][0]), int(rig_cfg["foot_pivot_px"][1])
    exp_cols = int(rig_cfg["sheet_cols"])
    exp_rows = len(rig_cfg["directions"])

    pack_items: List[PackInputItem] = []
    for p in png_files:
        meta_path = p.with_suffix(".meta.json")
        if meta_path.exists():
            meta = json.loads(meta_path.read_text(encoding="utf-8"))
            is_sheet = meta.get("kind") == "synced_sheet"
            pivot = tuple(meta.get("pivot_norm", [0.5, 0.5]))
            pack_items.append(
                PackInputItem(
                    region_id=p.stem,
                    image_path=p,
                    pivot_norm=(float(pivot[0]), float(pivot[1])),
                    is_sheet=is_sheet,
                    cols=int(meta.get("cols", 1)),
                    rows=int(meta.get("rows", 1)),
                    cell_size_px=(
                        int(meta.get("cell_size_px", [0, 0])[0]),
                        int(meta.get("cell_size_px", [0, 0])[1]),
                    ),
                )
            )
        else:
            img = Image.open(p)
            if img.size == (exp_cols * cell_w, exp_rows * cell_h):
                pack_items.append(
                    PackInputItem(
                        region_id=p.stem,
                        image_path=p,
                        pivot_norm=(foot_x / cell_w, 1.0 - (foot_y / cell_h)),
                        is_sheet=True,
                        cols=exp_cols,
                        rows=exp_rows,
                        cell_size_px=(cell_w, cell_h),
                    )
                )
            else:
                pack_items.append(
                    PackInputItem(
                        region_id=p.stem,
                        image_path=p,
                        pivot_norm=(0.5, 0.5),
                        is_sheet=False,
                    )
                )

    manifest = pack_atlas(
        items=pack_items,
        out_dir=out_dir,
        atlas_name=atlas_name,
        pad_px=args.pad_px,
        extrude_edge=args.extrude_edge,
        flip_uv_y=args.flip_uv_y,
    )
    if args.asset_ids_out:
        write_asset_ids_header(rig_cfg, {"visuals": []}, Path(args.asset_ids_out))
    print(f"Packed {len(manifest['regions'])} region(s) into {out_dir / (atlas_name + '.atlas.json')}")
    print(f"Sockets exported -> {sockets_out}")
    return 0


def _cmd_equip(args: argparse.Namespace) -> int:
    summary = equip_asset(
        raw_path=Path(args.raw_png),
        recipe_path=Path(args.recipe),
        visual_id=args.visual_id,
        layer=args.layer,
        kind=args.kind,
        socket=args.socket,
        palette_id=args.palette,
        z_bias=args.z_bias,
        grip_px=args.grip_px,
        extract_grip_marker=args.extract_grip_marker,
        mode=args.mode,
        remove_bg=args.remove_bg,
        merge_gap_px=args.merge_gap_px,
        fit_mode=args.fit,
    )
    print(
        f"Equipped '{args.visual_id}' ({args.kind} -> layer '{args.layer}'). "
        f"Rebuilt {summary['assets_total']} asset(s) -> {summary['catalog_out']}"
    )
    return 0


def _cmd_build(args: argparse.Namespace) -> int:
    summary = build_recipe(Path(args.recipe), incremental=args.incremental)
    print(
        f"Build complete: {summary['assets_total']} asset(s) "
        f"({summary['assets_cached']} cached) -> {summary['catalog_out']}"
    )
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="sprite_pack.py",
        description="Developer-first composite sprite scaffolding, messy-sheet normalizer, socket extractor & atlas packer.",
        epilog=(
            "Typical 4-step workflow:\n"
            "  1. python3 tools/sprite_pipeline/sprite_pack.py init-rig --preset iso-4way --cell 48x48 --cols 12 --out assets/hero\n"
            "  2. python3 tools/sprite_pipeline/sprite_pack.py preview raw_body.png --rig-config assets/hero/rig_config.json --out preview.png\n"
            "  3. python3 tools/sprite_pipeline/sprite_pack.py equip raw_body.png --recipe assets/hero/sprite_pack.json --visual-id hero_body --layer body --kind synced_sheet\n"
            "  4. python3 tools/sprite_pipeline/sprite_pack.py build assets/hero/sprite_pack.json --incremental"
        ),
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    sub = parser.add_subparsers(dest="command", required=True)

    # 1. init-rig
    p_init = sub.add_parser(
        "init-rig",
        help="Scaffold a rig_config.json, sprite_pack.json, socket template PNG & swatch legend.",
        epilog="Example: sprite_pack.py init-rig --preset iso-4way --cell 48x48 --cols 12 --out assets/hero",
    )
    p_init.add_argument("--preset", choices=list(PRESET_DEFINITIONS.keys()), required=True)
    p_init.add_argument("--cell", default="48x48", help="Cell WxH pixels (default: 48x48).")
    p_init.add_argument("--cols", type=int, default=8, help="Total animation columns across sheet.")
    p_init.add_argument("--out", required=True, help="Output project folder.")
    p_init.add_argument("--rig-id", default="", help="Optional custom rig_id string.")
    p_init.set_defaults(func=_cmd_init_rig)

    # 2. preview
    p_prev = sub.add_parser(
        "preview",
        help="Visual dry-run: annotate detected slices, pivots & rows without modifying assets.",
        epilog="Example: sprite_pack.py preview messy.png --rig-config rig_config.json --out preview.png",
    )
    p_prev.add_argument("raw_png", help="Path to raw PNG sheet or sprite.")
    p_prev.add_argument("--rig-config", required=True, help="Path to rig_config.json.")
    p_prev.add_argument("--mode", choices=["auto", "islands", "grid", "single"], default="auto")
    p_prev.add_argument("--remove-bg", default="none", help="none|auto|corner|#RRGGBB")
    p_prev.add_argument("--bg-tolerance", type=int, default=12)
    p_prev.add_argument("--alpha-cutoff", type=int, default=16)
    p_prev.add_argument("--merge-gap-px", type=int, default=0)
    p_prev.add_argument("--cols", type=int, default=None)
    p_prev.add_argument("--rows", type=int, default=None)
    p_prev.add_argument("--margin", type=int, default=None)
    p_prev.add_argument("--gutter", type=int, default=None)
    p_prev.add_argument("--grip-px", default=None, help="Static sprite grip pixel 'X,Y'.")
    p_prev.add_argument("--out", required=True, help="Output annotated preview PNG.")
    p_prev.set_defaults(func=_cmd_preview)

    # 3. normalize
    p_norm = sub.add_parser(
        "normalize",
        help="Strip chroma background, slice messy grids/islands, and lock frames onto foot_pivot_px.",
        epilog="Example: sprite_pack.py normalize messy.png --rig-config rig_config.json --remove-bg auto --out clean.png",
    )
    p_norm.add_argument("raw_png", help="Input raw sprite sheet or static sprite.")
    p_norm.add_argument("--rig-config", required=True, help="Path to rig_config.json.")
    p_norm.add_argument("--mode", choices=["auto", "islands", "grid", "single"], default="auto")
    p_norm.add_argument("--remove-bg", default="none", help="none|auto|corner|#RRGGBB")
    p_norm.add_argument("--bg-tolerance", type=int, default=12)
    p_norm.add_argument("--alpha-cutoff", type=int, default=16)
    p_norm.add_argument("--merge-gap-px", type=int, default=0)
    p_norm.add_argument("--cols", type=int, default=None)
    p_norm.add_argument("--rows", type=int, default=None)
    p_norm.add_argument("--margin", type=int, default=None)
    p_norm.add_argument("--gutter", type=int, default=None)
    p_norm.add_argument("--fit", choices=["none", "downscale-nearest", "integer-scale"], default="none")
    p_norm.add_argument("--grip-px", default=None, help="Grip X,Y for --mode single.")
    p_norm.add_argument("--extract-grip-marker", action="store_true")
    p_norm.add_argument("--verify-out", default=None, help="Optional onion-skin verification PNG.")
    p_norm.add_argument("--out-meta", default=None, help="Optional normalized metadata JSON path.")
    p_norm.add_argument("--out", required=True, help="Output normalized PNG path.")
    p_norm.set_defaults(func=_cmd_normalize)

    # 4. pack
    p_pack = sub.add_parser(
        "pack",
        help="Extract socket poses from *_sockets.png and shelf-pack sprites into a power-of-2 atlas.",
        epilog="Example: sprite_pack.py pack --rig-config rig_config.json --sockets-img sockets.png --inputs raw/ --out-dir packed/",
    )
    p_pack.add_argument("--rig-config", required=True, help="Path to rig_config.json.")
    p_pack.add_argument("--sockets-img", default=None, help="Optional painted sockets PNG.")
    p_pack.add_argument("--inputs", nargs="+", required=True, help="Normalized PNGs, dirs, or globs.")
    p_pack.add_argument("--pad-px", type=int, default=1)
    p_pack.add_argument("--extrude-edge", action="store_true")
    p_pack.add_argument("--flip-uv-y", dest="flip_uv_y", action="store_true", default=True)
    p_pack.add_argument("--no-flip-uv-y", dest="flip_uv_y", action="store_false")
    p_pack.add_argument("--atlas-name", default=None)
    p_pack.add_argument("--asset-ids-out", default=None)
    p_pack.add_argument("--out-dir", required=True)
    p_pack.set_defaults(func=_cmd_pack)

    # 5. equip
    p_equip = sub.add_parser(
        "equip",
        help="One-command normalize + pack + register a raw PNG in sprite_pack.json & visual_catalog.json.",
        epilog="Example: sprite_pack.py equip sword.png --recipe sprite_pack.json --visual-id iron_sword --layer main_hand --kind socket_sprite --socket main_hand --grip-px 5,20",
    )
    p_equip.add_argument("raw_png", help="Raw sheet or socket sprite PNG.")
    p_equip.add_argument("--recipe", required=True, help="Path to sprite_pack.json.")
    p_equip.add_argument("--visual-id", required=True)
    p_equip.add_argument("--layer", required=True)
    p_equip.add_argument("--kind", choices=["synced_sheet", "socket_sprite"], required=True)
    p_equip.add_argument("--socket", default=None, help="Required when --kind socket_sprite.")
    p_equip.add_argument("--palette", type=int, default=0)
    p_equip.add_argument("--z-bias", type=int, default=0)
    p_equip.add_argument("--grip-px", default=None)
    p_equip.add_argument("--extract-grip-marker", action="store_true")
    p_equip.add_argument("--mode", choices=["auto", "islands", "grid", "single"], default="auto")
    p_equip.add_argument("--remove-bg", default="none")
    p_equip.add_argument("--merge-gap-px", type=int, default=0)
    p_equip.add_argument("--fit", choices=["none", "downscale-nearest", "integer-scale"], default="none")
    p_equip.set_defaults(func=_cmd_equip)

    # 6. build
    p_build = sub.add_parser(
        "build",
        help="Reproducibly normalize, extract sockets, pack atlas, and generate visual_catalog.json.",
        epilog="Example: sprite_pack.py build assets/hero/sprite_pack.json --incremental",
    )
    p_build.add_argument("recipe", help="Path to sprite_pack.json.")
    p_build.add_argument("--incremental", action="store_true")
    p_build.set_defaults(func=_cmd_build)

    return parser


def main(argv: Optional[List[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except Exception as exc:  # noqa: BLE001
        sys.stderr.write(f"Error: {exc}\n")
        return 1


if __name__ == "__main__":
    sys.exit(main())
