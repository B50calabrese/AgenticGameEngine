"""Declarative `sprite_pack.json` build runner and one-command `equip` registration."""

from __future__ import annotations

import hashlib
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from .packer import PackInputItem, pack_atlas, write_asset_ids_header
from .slicer import normalize_sheet, normalize_single
from .sockets import extract_sockets


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def _parse_grip(grip_str: Optional[str]) -> Optional[Tuple[int, int]]:
    if not grip_str:
        return None
    parts = grip_str.split(",")
    if len(parts) != 2:
        raise ValueError(f"Expected X,Y for --grip-px, got '{grip_str}'")
    return int(parts[0].strip()), int(parts[1].strip())


def build_recipe(recipe_path: Path, incremental: bool = False) -> Dict[str, Any]:
    project_root = recipe_path.parent
    recipe = json.loads(recipe_path.read_text(encoding="utf-8"))

    rig_path = (project_root / recipe["rig_config"]).resolve()
    rig_cfg = json.loads(rig_path.read_text(encoding="utf-8"))

    output_cfg = recipe.get("output", {})
    atlas_dir = (project_root / output_cfg.get("atlas_dir", "packed")).resolve()
    atlas_name = output_cfg.get("atlas_name", f"{rig_cfg['rig_id']}_atlas")
    pad_px = int(output_cfg.get("pad_px", 1))
    extrude_edge = bool(output_cfg.get("extrude_edge", False))
    flip_uv_y = bool(output_cfg.get("flip_uv_y", True))

    sockets_out = (project_root / output_cfg.get("sockets_out", f"packed/{rig_cfg['rig_id']}.sockets.json")).resolve()
    catalog_out = (project_root / output_cfg.get("catalog_out", "packed/visual_catalog.json")).resolve()

    sockets_img_rel = recipe.get("sockets_img") or rig_cfg.get("sockets_img")
    sockets_img_path = (project_root / sockets_img_rel).resolve() if sockets_img_rel else None

    cache_path = atlas_dir / ".sprite_pack_cache.json"
    cache: Dict[str, Any] = {}
    if incremental and cache_path.exists():
        cache = json.loads(cache_path.read_text(encoding="utf-8"))

    norm_dir = atlas_dir / "_normalized"
    norm_dir.mkdir(parents=True, exist_ok=True)

    pack_items: List[PackInputItem] = []
    visuals_out: List[Dict[str, Any]] = []
    skipped_normalize = 0

    for asset in recipe.get("assets", []):
        visual_id = asset["visual_id"]
        kind = asset["kind"]
        src_path = (project_root / asset["source"]).resolve()
        norm_png = norm_dir / f"{visual_id}.png"
        norm_meta_path = norm_dir / f"{visual_id}.meta.json"

        sig = json.dumps(
            {"sha": _sha256_file(src_path), "asset": asset, "rig": rig_cfg["frame_size_px"]},
            sort_keys=True,
        )
        sig_hash = hashlib.sha256(sig.encode("utf-8")).hexdigest()

        if (
            incremental
            and cache.get("assets", {}).get(visual_id) == sig_hash
            and norm_png.exists()
            and norm_meta_path.exists()
        ):
            meta = json.loads(norm_meta_path.read_text(encoding="utf-8"))
            skipped_normalize += 1
        else:
            if kind == "synced_sheet":
                meta = normalize_sheet(
                    src_path,
                    rig_cfg,
                    norm_png,
                    mode=asset.get("mode", "auto"),
                    remove_bg_mode=asset.get("remove_bg", "none"),
                    bg_tolerance=int(asset.get("bg_tolerance", 12)),
                    alpha_cutoff=int(asset.get("alpha_cutoff", 16)),
                    merge_gap_px=int(asset.get("merge_gap_px", 0)),
                    cols=asset.get("cols"),
                    rows=asset.get("rows"),
                    margin=asset.get("margin"),
                    gutter=asset.get("gutter"),
                    fit_mode=asset.get("fit", "none"),
                    out_meta=norm_meta_path,
                )
            elif kind == "socket_sprite":
                grip = None
                if asset.get("grip_px"):
                    grip = (int(asset["grip_px"][0]), int(asset["grip_px"][1]))
                meta = normalize_single(
                    src_path,
                    norm_png,
                    remove_bg_mode=asset.get("remove_bg", "none"),
                    bg_tolerance=int(asset.get("bg_tolerance", 12)),
                    alpha_cutoff=int(asset.get("alpha_cutoff", 16)),
                    grip_px=grip,
                    extract_grip_marker=bool(asset.get("extract_grip_marker", False)),
                    out_meta=norm_meta_path,
                )
            else:
                raise ValueError(f"Unsupported asset kind '{kind}' for visual '{visual_id}'")

            cache.setdefault("assets", {})[visual_id] = sig_hash

        region_id = asset.get("region_id", visual_id)
        if kind == "synced_sheet":
            pack_items.append(
                PackInputItem(
                    region_id=region_id,
                    image_path=norm_png,
                    pivot_norm=(meta["pivot_norm"][0], meta["pivot_norm"][1]),
                    is_sheet=True,
                    cols=int(meta["cols"]),
                    rows=int(meta["rows"]),
                    cell_size_px=(int(meta["cell_size_px"][0]), int(meta["cell_size_px"][1])),
                )
            )
        else:
            pack_items.append(
                PackInputItem(
                    region_id=region_id,
                    image_path=norm_png,
                    pivot_norm=(meta["pivot_norm"][0], meta["pivot_norm"][1]),
                    is_sheet=False,
                )
            )

        visual_entry: Dict[str, Any] = {
            "visual_id": visual_id,
            "rig_id": rig_cfg["rig_id"],
            "mode": kind,
            "layer": asset["layer"],
            "region_id": region_id,
            "palette_id": int(asset.get("palette_id", 0)),
            "z_bias": int(asset.get("z_bias", 0)),
        }
        if kind == "socket_sprite":
            visual_entry["socket"] = asset["socket"]
        if asset.get("tint"):
            visual_entry["tint"] = asset["tint"]
        visuals_out.append(visual_entry)

    # Socket extraction
    rig_sig = hashlib.sha256(
        (rig_path.read_text(encoding="utf-8") + (_sha256_file(sockets_img_path) if sockets_img_path and sockets_img_path.exists() else "")).encode("utf-8")
    ).hexdigest()
    if not (incremental and cache.get("sockets") == rig_sig and sockets_out.exists()):
        extract_sockets(rig_cfg, sockets_img_path, sockets_out)
        cache["sockets"] = rig_sig

    # Pack atlas
    if pack_items:
        pack_atlas(
            pack_items,
            atlas_dir,
            atlas_name,
            pad_px=pad_px,
            extrude_edge=extrude_edge,
            flip_uv_y=flip_uv_y,
        )

    catalog_data = {
        "schema_version": 1,
        "visuals": visuals_out,
    }
    catalog_out.parent.mkdir(parents=True, exist_ok=True)
    catalog_out.write_text(json.dumps(catalog_data, indent=2) + "\n", encoding="utf-8")

    asset_ids_rel = output_cfg.get("asset_ids_out")
    if asset_ids_rel:
        write_asset_ids_header(rig_cfg, catalog_data, (project_root / asset_ids_rel).resolve())

    cache_path.write_text(json.dumps(cache, indent=2) + "\n", encoding="utf-8")
    return {
        "assets_total": len(pack_items),
        "assets_cached": skipped_normalize,
        "sockets_out": str(sockets_out),
        "catalog_out": str(catalog_out),
    }


def equip_asset(
    raw_path: Path,
    recipe_path: Path,
    visual_id: str,
    layer: str,
    kind: str,
    socket: Optional[str] = None,
    palette_id: int = 0,
    z_bias: int = 0,
    grip_px: Optional[str] = None,
    extract_grip_marker: bool = False,
    mode: str = "auto",
    remove_bg: str = "none",
    merge_gap_px: int = 0,
    fit_mode: str = "none",
) -> Dict[str, Any]:
    if kind == "socket_sprite" and not socket:
        raise ValueError("--socket is required when --kind socket_sprite")

    project_root = recipe_path.parent
    recipe = json.loads(recipe_path.read_text(encoding="utf-8"))

    # Copy or reference raw source relative to project root
    raw_abs = raw_path.resolve()
    try:
        rel_src = raw_abs.relative_to(project_root.resolve()).as_posix()
    except ValueError:
        dest_sub = "raw/sheets" if kind == "synced_sheet" else "raw/sprites"
        dest_dir = project_root / dest_sub
        dest_dir.mkdir(parents=True, exist_ok=True)
        dest_file = dest_dir / raw_abs.name
        dest_file.write_bytes(raw_abs.read_bytes())
        rel_src = f"{dest_sub}/{raw_abs.name}"

    entry: Dict[str, Any] = {
        "visual_id": visual_id,
        "layer": layer,
        "kind": kind,
        "source": rel_src,
        "mode": mode,
        "remove_bg": remove_bg,
        "palette_id": palette_id,
        "z_bias": z_bias,
    }
    if merge_gap_px > 0:
        entry["merge_gap_px"] = merge_gap_px
    if fit_mode != "none":
        entry["fit"] = fit_mode
    if socket:
        entry["socket"] = socket
    parsed_grip = _parse_grip(grip_px)
    if parsed_grip is not None:
        entry["grip_px"] = [parsed_grip[0], parsed_grip[1]]
    if extract_grip_marker:
        entry["extract_grip_marker"] = True

    assets = recipe.setdefault("assets", [])
    replaced = False
    for idx, existing in enumerate(assets):
        if existing.get("visual_id") == visual_id:
            assets[idx] = entry
            replaced = True
            break
    if not replaced:
        assets.append(entry)

    recipe_path.write_text(json.dumps(recipe, indent=2) + "\n", encoding="utf-8")
    return build_recipe(recipe_path, incremental=False)
