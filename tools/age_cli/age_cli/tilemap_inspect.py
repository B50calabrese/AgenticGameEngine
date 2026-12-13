"""Inspect tilemaps and bake greedy AABB colliders matching BakeTilemapColliders."""

from dataclasses import dataclass, field
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Set, Tuple

from .kv_format import (
    get_bool,
    get_float,
    get_int,
    get_string,
    get_uint32,
    parse_kv_file,
    parse_solid_tiles,
    parse_tile_flags,
    split_int_vector,
)

# TileFlagBits from include/engine/renderer/tileset.h
FLAG_NONE = 0
FLAG_SOLID = 1 << 0
FLAG_ONE_WAY = 1 << 1
FLAG_HAZARD = 1 << 2
FLAG_TRIGGER = 1 << 3
FLAG_CLIMBABLE = 1 << 4

DEFAULT_LAYER = 0x00000001
DEFAULT_MASK = 0xFFFFFFFF


@dataclass
class TileLayerData:
    name: str
    tiles: List[int]
    offset: Tuple[float, float] = (0.0, 0.0)
    z_order: float = 0.0
    visible: bool = True
    collidable: bool = True
    collision_layer: int = DEFAULT_LAYER
    collision_mask: int = DEFAULT_MASK


@dataclass
class TilemapData:
    entity_index: Optional[int]
    tag: str
    origin: Tuple[float, float]
    width: int
    height: int
    tile_size: float
    solid_tiles: Set[int] = field(default_factory=set)
    tile_flags: Dict[int, int] = field(default_factory=dict)
    tiles: List[int] = field(default_factory=list)
    layers: List[TileLayerData] = field(default_factory=list)


@dataclass
class ColliderCellSpec:
    active: bool = False
    layer: int = DEFAULT_LAYER
    mask: int = DEFAULT_MASK
    flags: int = FLAG_NONE
    is_trigger: bool = False

    def can_merge_with(self, other: "ColliderCellSpec") -> bool:
        return (
            self.active
            and other.active
            and self.layer == other.layer
            and self.mask == other.mask
            and self.flags == other.flags
            and self.is_trigger == other.is_trigger
        )


@dataclass
class TileColliderRect:
    x: float
    y: float
    width: float
    height: float
    collision_layer: int
    collision_mask: int
    flags: int
    is_trigger: bool

    def to_dict(self) -> Dict[str, Any]:
        return {
            "x": self.x,
            "y": self.y,
            "width": self.width,
            "height": self.height,
            "collision_layer": self.collision_layer,
            "collision_mask": self.collision_mask,
            "flags": self.flags,
            "is_trigger": self.is_trigger,
        }


def get_tile_flags(tilemap: TilemapData, tile_id: int) -> int:
    if tile_id < 0:
        return FLAG_NONE
    flags = tilemap.tile_flags.get(tile_id, FLAG_NONE)
    if tile_id in tilemap.solid_tiles:
        flags |= FLAG_SOLID
    return flags


def resolve_cell_collider_spec(
    tilemap: TilemapData, tile_id: int, default_layer: int, default_mask: int
) -> ColliderCellSpec:
    """Matches ResolveCellColliderSpec in src/engine/renderer/tilemap.cpp."""
    if tile_id < 0:
        return ColliderCellSpec()

    flags = get_tile_flags(tilemap, tile_id)
    in_solid_set = tile_id in tilemap.solid_tiles
    has_colliding_flag = bool(flags & (FLAG_SOLID | FLAG_ONE_WAY | FLAG_TRIGGER))
    if not in_solid_set and not has_colliding_flag:
        return ColliderCellSpec()

    if in_solid_set:
        flags |= FLAG_SOLID
    is_trigger = bool(flags & FLAG_TRIGGER) and not bool(flags & (FLAG_SOLID | FLAG_ONE_WAY))
    return ColliderCellSpec(
        active=True,
        layer=default_layer,
        mask=default_mask,
        flags=flags,
        is_trigger=is_trigger,
    )


def _bake_grid_colliders(
    tilemap: TilemapData,
    grid: List[int],
    origin: Tuple[float, float],
    default_layer: int,
    default_mask: int,
) -> Tuple[List[TileColliderRect], int]:
    """Greedy horizontal-then-vertical AABB merge matching BakeGridColliders."""
    expected = tilemap.width * tilemap.height
    if tilemap.width <= 0 or tilemap.height <= 0 or tilemap.tile_size <= 0.0 or len(grid) < expected:
        return [], 0

    visited = [False] * expected
    raw_collidable_cells = 0
    rects: List[TileColliderRect] = []

    def idx(x: int, y: int) -> int:
        return y * tilemap.width + x

    for y in range(tilemap.height):
        for x in range(tilemap.width):
            cell_spec = resolve_cell_collider_spec(
                tilemap, grid[idx(x, y)], default_layer, default_mask
            )
            if cell_spec.active:
                raw_collidable_cells += 1
            if visited[idx(x, y)] or not cell_spec.active:
                continue

            run_w = 1
            while x + run_w < tilemap.width and not visited[idx(x + run_w, y)]:
                next_spec = resolve_cell_collider_spec(
                    tilemap, grid[idx(x + run_w, y)], default_layer, default_mask
                )
                if not cell_spec.can_merge_with(next_spec):
                    break
                run_w += 1

            run_h = 1
            can_expand = True
            while y + run_h < tilemap.height and can_expand:
                for dx in range(run_w):
                    if visited[idx(x + dx, y + run_h)]:
                        can_expand = False
                        break
                    row_spec = resolve_cell_collider_spec(
                        tilemap, grid[idx(x + dx, y + run_h)], default_layer, default_mask
                    )
                    if not cell_spec.can_merge_with(row_spec):
                        can_expand = False
                        break
                if can_expand:
                    run_h += 1

            for dy in range(run_h):
                for dx in range(run_w):
                    visited[idx(x + dx, y + dy)] = True

            rects.append(
                TileColliderRect(
                    x=origin[0] + float(x) * tilemap.tile_size,
                    y=origin[1] + float(y) * tilemap.tile_size,
                    width=float(run_w) * tilemap.tile_size,
                    height=float(run_h) * tilemap.tile_size,
                    collision_layer=cell_spec.layer,
                    collision_mask=cell_spec.mask,
                    flags=cell_spec.flags,
                    is_trigger=cell_spec.is_trigger,
                )
            )

    return rects, raw_collidable_cells


def bake_tilemap_colliders(
    tilemap: TilemapData,
    default_base_layer: int = DEFAULT_LAYER,
    default_base_mask: int = DEFAULT_MASK,
) -> Tuple[List[TileColliderRect], int]:
    """Bakes greedy AABB collider rects across base grid or layers."""
    if tilemap.width <= 0 or tilemap.height <= 0 or tilemap.tile_size <= 0.0:
        return [], 0

    if not tilemap.layers:
        return _bake_grid_colliders(
            tilemap, tilemap.tiles, tilemap.origin, default_base_layer, default_base_mask
        )

    all_rects: List[TileColliderRect] = []
    total_raw_cells = 0
    for layer in tilemap.layers:
        if not layer.collidable:
            continue
        layer_origin = (
            tilemap.origin[0] + layer.offset[0],
            tilemap.origin[1] + layer.offset[1],
        )
        rects, raw_count = _bake_grid_colliders(
            tilemap,
            layer.tiles,
            layer_origin,
            layer.collision_layer,
            layer.collision_mask,
        )
        all_rects.extend(rects)
        total_raw_cells += raw_count
    return all_rects, total_raw_cells


def load_tilemaps_from_scene(
    scene_path: Path,
    entity_index: Optional[int] = None,
    tag_filter: Optional[str] = None,
) -> List[Tuple[TilemapData, int, int]]:
    """Extracts TilemapComponent entities from a .scene file."""
    entries = parse_kv_file(scene_path)
    count = max(0, get_int(entries, "count", 0))
    results: List[Tuple[TilemapData, int, int]] = []

    for i in range(count):
        if entity_index is not None and i != entity_index:
            continue
        p = f"e{i}."
        if not get_bool(entries, p + "has_tm", False):
            continue
        tag = get_string(entries, p + "tag", "")
        if tag_filter is not None and tag != tag_filter:
            continue

        px = get_float(entries, p + "px", 0.0) if get_bool(entries, p + "has_tf", False) else 0.0
        py = get_float(entries, p + "py", 0.0) if get_bool(entries, p + "has_tf", False) else 0.0
        ox = get_float(entries, p + "tm.ox", 0.0)
        oy = get_float(entries, p + "tm.oy", 0.0)

        width = max(0, get_int(entries, p + "tm.w", 0))
        height = max(0, get_int(entries, p + "tm.h", 0))
        tile_size = get_float(entries, p + "tm.ts", 32.0)
        tm_layer = get_uint32(entries, p + "tm.clayer", DEFAULT_LAYER)
        tm_mask = get_uint32(entries, p + "tm.cmask", DEFAULT_MASK)

        solid_tiles = parse_solid_tiles(get_string(entries, p + "tm.solid", ""))
        tile_flags = parse_tile_flags(get_string(entries, p + "tm.flags", ""))
        base_tiles = split_int_vector(get_string(entries, p + "tm.tiles", ""))

        lcount = max(0, get_int(entries, p + "tm.lcount", 0))
        layers: List[TileLayerData] = []
        for li in range(lcount):
            lp = f"{p}tm.l{li}."
            layers.append(
                TileLayerData(
                    name=get_string(entries, lp + "name", f"layer_{li}"),
                    tiles=split_int_vector(get_string(entries, lp + "tiles", "")),
                    offset=(get_float(entries, lp + "ox", 0.0), get_float(entries, lp + "oy", 0.0)),
                    z_order=get_float(entries, lp + "z", 0.0),
                    visible=get_bool(entries, lp + "vis", True),
                    collidable=get_bool(entries, lp + "col", True),
                    collision_layer=get_uint32(entries, lp + "clayer", DEFAULT_LAYER),
                    collision_mask=get_uint32(entries, lp + "cmask", DEFAULT_MASK),
                )
            )

        results.append(
            (
                TilemapData(
                    entity_index=i,
                    tag=tag,
                    origin=(px + ox, py + oy),
                    width=width,
                    height=height,
                    tile_size=tile_size,
                    solid_tiles=solid_tiles,
                    tile_flags=tile_flags,
                    tiles=base_tiles,
                    layers=layers,
                ),
                tm_layer,
                tm_mask,
            )
        )
    return results


def load_tilemap_from_json(json_path: Path) -> Tuple[TilemapData, int, int]:
    """Loads a standalone JSON tilemap description."""
    raw = json.loads(json_path.read_text(encoding="utf-8"))
    if not isinstance(raw, dict):
        raise ValueError("Tilemap JSON root must be an object")

    origin_raw = raw.get("origin", [0.0, 0.0])
    origin = (float(origin_raw[0]), float(origin_raw[1]))
    width = int(raw.get("width", 0))
    height = int(raw.get("height", 0))
    tile_size = float(raw.get("tile_size", 32.0))
    solid_tiles = {int(t) for t in raw.get("solid_tiles", []) if int(t) >= 0}
    tile_flags = {int(k): (int(v) & 0xFFFFFFFF) for k, v in raw.get("tile_flags", {}).items()}
    tiles = [int(t) for t in raw.get("tiles", [])]

    layers: List[TileLayerData] = []
    for li, ldata in enumerate(raw.get("layers", [])):
        loff = ldata.get("offset", [0.0, 0.0])
        layers.append(
            TileLayerData(
                name=str(ldata.get("name", f"layer_{li}")),
                tiles=[int(t) for t in ldata.get("tiles", [])],
                offset=(float(loff[0]), float(loff[1])),
                z_order=float(ldata.get("z_order", 0.0)),
                visible=bool(ldata.get("visible", True)),
                collidable=bool(ldata.get("collidable", True)),
                collision_layer=int(ldata.get("collision_layer", DEFAULT_LAYER)) & 0xFFFFFFFF,
                collision_mask=int(ldata.get("collision_mask", DEFAULT_MASK)) & 0xFFFFFFFF,
            )
        )

    tm_layer = int(raw.get("collision_layer", DEFAULT_LAYER)) & 0xFFFFFFFF
    tm_mask = int(raw.get("collision_mask", DEFAULT_MASK)) & 0xFFFFFFFF
    tm = TilemapData(
        entity_index=None,
        tag=str(raw.get("tag", json_path.stem)),
        origin=origin,
        width=width,
        height=height,
        tile_size=tile_size,
        solid_tiles=solid_tiles,
        tile_flags=tile_flags,
        tiles=tiles,
        layers=layers,
    )
    return tm, tm_layer, tm_mask


def format_ascii_grid(tilemap: TilemapData, grid: List[int]) -> str:
    """Renders top-down (y = height-1 down to 0) ASCII grid matching bottom-left Y-up."""
    lines: List[str] = []
    for y in range(tilemap.height - 1, -1, -1):
        row_chars: List[str] = []
        for x in range(tilemap.width):
            idx = y * tilemap.width + x
            tile_id = grid[idx] if idx < len(grid) else -1
            if tile_id < 0:
                row_chars.append(".")
                continue
            flags = get_tile_flags(tilemap, tile_id)
            if flags & FLAG_SOLID:
                row_chars.append("#")
            elif flags & FLAG_ONE_WAY:
                row_chars.append("=")
            elif flags & FLAG_TRIGGER:
                row_chars.append("T")
            else:
                row_chars.append("*")
        lines.append("".join(row_chars))
    return "\n".join(lines)


def inspect_tilemap_source(
    input_path: Path,
    entity_index: Optional[int] = None,
    tag_filter: Optional[str] = None,
) -> List[Dict[str, Any]]:
    """Inspects tilemap(s) from a .scene or .json file."""
    if input_path.suffix == ".json":
        items = [load_tilemap_from_json(input_path)]
    else:
        items = load_tilemaps_from_scene(
            input_path, entity_index=entity_index, tag_filter=tag_filter
        )

    reports: List[Dict[str, Any]] = []
    for tm, base_layer, base_mask in items:
        rects, raw_cells = bake_tilemap_colliders(
            tm, default_base_layer=base_layer, default_base_mask=base_mask
        )
        merged_count = len(rects)
        reduction_pct = (
            (100.0 * float(raw_cells - merged_count) / float(raw_cells))
            if raw_cells > 0
            else 0.0
        )

        layer_entries: List[Dict[str, Any]] = []
        if tm.layers:
            for layer in tm.layers:
                non_empty = sum(1 for t in layer.tiles if t >= 0)
                layer_entries.append(
                    {
                        "name": layer.name,
                        "z_order": layer.z_order,
                        "visible": layer.visible,
                        "collidable": layer.collidable,
                        "offset": [layer.offset[0], layer.offset[1]],
                        "non_empty": non_empty,
                        "ascii": format_ascii_grid(tm, layer.tiles),
                    }
                )
        else:
            non_empty = sum(1 for t in tm.tiles if t >= 0)
            layer_entries.append(
                {
                    "name": "<base>",
                    "z_order": 0.0,
                    "visible": True,
                    "collidable": True,
                    "offset": [0.0, 0.0],
                    "non_empty": non_empty,
                    "ascii": format_ascii_grid(tm, tm.tiles),
                }
            )

        reports.append(
            {
                "entity_index": tm.entity_index,
                "tag": tm.tag,
                "width": tm.width,
                "height": tm.height,
                "tile_size": tm.tile_size,
                "origin": [tm.origin[0], tm.origin[1]],
                "raw_collidable_cells": raw_cells,
                "merged_collider_count": merged_count,
                "reduction_percent": round(reduction_pct, 2),
                "layers": layer_entries,
                "colliders": [r.to_dict() for r in rects],
            }
        )
    return reports


def format_inspection_text(reports: List[Dict[str, Any]], show_ascii: bool = False) -> str:
    if not reports:
        return "No tilemap entities found.\n"

    lines: List[str] = []
    for rep in reports:
        eid = rep["entity_index"]
        header = f"Tilemap '{rep['tag']}'" if eid is None else f"Tilemap e{eid} ('{rep['tag']}')"
        lines.append(
            f"{header}: {rep['width']}x{rep['height']} tiles @ {rep['tile_size']}px, "
            f"origin=({rep['origin'][0]}, {rep['origin'][1]})"
        )
        lines.append(
            f"  Colliders: {rep['raw_collidable_cells']} cells -> {rep['merged_collider_count']} merged AABBs "
            f"({rep['reduction_percent']}% reduction)"
        )
        lines.append("  Layers:")
        for layer in rep["layers"]:
            lines.append(
                f"    - {layer['name']} (z={layer['z_order']}, visible={layer['visible']}, "
                f"collidable={layer['collidable']}, non_empty={layer['non_empty']})"
            )
            if show_ascii and layer["ascii"]:
                for row in layer["ascii"].splitlines():
                    lines.append(f"      {row}")
        if rep["colliders"]:
            lines.append("  Baked TileColliderRects:")
            for idx, r in enumerate(rep["colliders"]):
                lines.append(
                    f"    [{idx}] x={r['x']}, y={r['y']}, w={r['width']}, h={r['height']}, "
                    f"layer=0x{r['collision_layer']:X}, mask=0x{r['collision_mask']:X}, "
                    f"flags={r['flags']}, trigger={r['is_trigger']}"
                )
    return "\n".join(lines) + "\n"
