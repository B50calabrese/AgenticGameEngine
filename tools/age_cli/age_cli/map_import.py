"""Import Tiled (.tmj) and LDtk (.ldtk) level files into AgenticGameEngine .scene format."""

from dataclasses import dataclass, field
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Set, Tuple

from .kv_format import format_bool, format_float, serialize_kv
from .tilemap_inspect import (
    DEFAULT_LAYER,
    DEFAULT_MASK,
    FLAG_CLIMBABLE,
    FLAG_HAZARD,
    FLAG_NONE,
    FLAG_ONE_WAY,
    FLAG_SOLID,
    FLAG_TRIGGER,
)

TILED_FLIP_MASK = 0x1FFFFFFF


@dataclass
class ImportedLayer:
    name: str
    tiles: List[int]
    offset: Tuple[float, float] = (0.0, 0.0)
    z_order: float = 0.0
    visible: bool = True
    collidable: bool = True


@dataclass
class ImportedObject:
    tag: str
    x: float
    y: float
    width: float = 0.0
    height: float = 0.0
    is_trigger: bool = False


@dataclass
class ImportedMap:
    width: int
    height: int
    tile_size: float
    tileset_tex: str = ""
    tileset_columns: int = 1
    tileset_rows: int = 1
    solid_tiles: Set[int] = field(default_factory=set)
    tile_flags: Dict[int, int] = field(default_factory=dict)
    layers: List[ImportedLayer] = field(default_factory=list)
    objects: List[ImportedObject] = field(default_factory=list)


def _extract_tiled_properties(props_raw: Any) -> Dict[str, Any]:
    props: Dict[str, Any] = {}
    if isinstance(props_raw, list):
        for item in props_raw:
            if isinstance(item, dict) and "name" in item:
                props[str(item["name"])] = item.get("value")
    elif isinstance(props_raw, dict):
        for k, v in props_raw.items():
            props[str(k)] = v
    return props


def _flags_from_properties(props: Dict[str, Any]) -> int:
    flags = FLAG_NONE
    if bool(props.get("solid", False)):
        flags |= FLAG_SOLID
    if bool(props.get("one_way", False)):
        flags |= FLAG_ONE_WAY
    if bool(props.get("hazard", False)):
        flags |= FLAG_HAZARD
    if bool(props.get("trigger", False)):
        flags |= FLAG_TRIGGER
    if bool(props.get("climbable", False)):
        flags |= FLAG_CLIMBABLE
    return flags


def parse_tiled_map(raw: Dict[str, Any], tileset_tex_override: Optional[str] = None) -> ImportedMap:
    """Parses a Tiled JSON (.tmj) map into engine bottom-left coordinate conventions."""
    width = int(raw.get("width", 0))
    height = int(raw.get("height", 0))
    tile_w = float(raw.get("tilewidth", 32.0))
    tile_h = float(raw.get("tileheight", tile_w))
    if width <= 0 or height <= 0 or tile_w <= 0.0 or tile_h <= 0.0:
        raise ValueError("Tiled map must have positive width, height, tilewidth, and tileheight")

    tilesets = raw.get("tilesets", [])
    firstgid = 1
    tileset_columns = 1
    tileset_rows = 1
    discovered_tex = ""
    solid_tiles: Set[int] = set()
    tile_flags: Dict[int, int] = {}

    if isinstance(tilesets, list) and tilesets:
        primary_ts = tilesets[0]
        if isinstance(primary_ts, dict):
            firstgid = int(primary_ts.get("firstgid", 1))
            tileset_columns = max(1, int(primary_ts.get("columns", 1)))
            tilecount = int(primary_ts.get("tilecount", tileset_columns))
            tileset_rows = max(1, (tilecount + tileset_columns - 1) // tileset_columns)
            discovered_tex = str(primary_ts.get("image", ""))

        for ts in tilesets:
            if not isinstance(ts, dict):
                continue
            ts_tiles = ts.get("tiles", [])
            if not isinstance(ts_tiles, list):
                continue
            for tentry in ts_tiles:
                if not isinstance(tentry, dict) or "id" not in tentry:
                    continue
                tid = int(tentry["id"])
                if tid < 0:
                    continue
                props = _extract_tiled_properties(tentry.get("properties"))
                flags = _flags_from_properties(props)
                if flags != FLAG_NONE:
                    tile_flags[tid] = flags
                if flags & FLAG_SOLID:
                    solid_tiles.add(tid)

    tileset_tex = tileset_tex_override if tileset_tex_override is not None else discovered_tex

    layers: List[ImportedLayer] = []
    objects: List[ImportedObject] = []
    map_px_h = float(height) * tile_h

    raw_layers = raw.get("layers", [])
    if not isinstance(raw_layers, list):
        raise ValueError("Tiled map 'layers' must be a list")

    z_cursor = 0.0
    for layer in raw_layers:
        if not isinstance(layer, dict):
            continue
        ltype = str(layer.get("type", ""))
        lname = str(layer.get("name", f"layer_{len(layers)}"))
        lvis = bool(layer.get("visible", True))
        lox = float(layer.get("offsetx", 0.0))
        loy = -float(layer.get("offsety", 0.0))
        lprops = _extract_tiled_properties(layer.get("properties"))

        if ltype == "tilelayer":
            lw = int(layer.get("width", width))
            lh = int(layer.get("height", height))
            data = layer.get("data", [])
            if not isinstance(data, list) or len(data) != lw * lh:
                raise ValueError(
                    f"Tiled tilelayer '{lname}' expected {lw * lh} cells, got {len(data) if isinstance(data, list) else 'non-list'}"
                )
            if lw != width or lh != height:
                raise ValueError(
                    f"Tiled tilelayer '{lname}' dimensions ({lw}x{lh}) do not match map ({width}x{height})"
                )

            flipped_tiles = [-1] * (width * height)
            for ey in range(height):
                ty = height - 1 - ey
                for ex in range(width):
                    raw_gid = int(data[ty * width + ex])
                    gid = raw_gid & TILED_FLIP_MASK
                    if gid == 0:
                        flipped_tiles[ey * width + ex] = -1
                    else:
                        local_id = gid - firstgid
                        if local_id < 0:
                            local_id = gid - 1
                        flipped_tiles[ey * width + ex] = max(0, local_id)

            collidable = bool(lprops.get("collidable", True))
            layer_z = float(lprops.get("z_order", z_cursor))
            layers.append(
                ImportedLayer(
                    name=lname,
                    tiles=flipped_tiles,
                    offset=(lox, loy),
                    z_order=layer_z,
                    visible=lvis,
                    collidable=collidable,
                )
            )
            z_cursor += 1.0

        elif ltype == "objectgroup":
            objs = layer.get("objects", [])
            if not isinstance(objs, list):
                continue
            for obj_idx, obj in enumerate(objs):
                if not isinstance(obj, dict):
                    continue
                tag = str(
                    obj.get("name")
                    or obj.get("type")
                    or obj.get("class")
                    or f"{lname}_{obj_idx}"
                )
                ox = float(obj.get("x", 0.0))
                ow = float(obj.get("width", 0.0))
                oh = float(obj.get("height", 0.0))
                oy = map_px_h - float(obj.get("y", 0.0)) - oh
                oprops = _extract_tiled_properties(obj.get("properties"))
                objects.append(
                    ImportedObject(
                        tag=tag,
                        x=ox,
                        y=oy,
                        width=max(0.0, ow),
                        height=max(0.0, oh),
                        is_trigger=bool(oprops.get("trigger", False)),
                    )
                )

    return ImportedMap(
        width=width,
        height=height,
        tile_size=tile_w,
        tileset_tex=tileset_tex,
        tileset_columns=tileset_columns,
        tileset_rows=tileset_rows,
        solid_tiles=solid_tiles,
        tile_flags=tile_flags,
        layers=layers,
        objects=objects,
    )


def parse_ldtk_map(
    raw: Dict[str, Any],
    level_name: Optional[str] = None,
    tileset_tex_override: Optional[str] = None,
) -> ImportedMap:
    """Parses an LDtk (.ldtk) level into engine bottom-left coordinate conventions."""
    levels = raw.get("levels", [])
    if not isinstance(levels, list) or not levels:
        raise ValueError("LDtk file contains no 'levels'")

    selected: Optional[Dict[str, Any]] = None
    if level_name is not None:
        for lvl in levels:
            if isinstance(lvl, dict) and str(lvl.get("identifier", "")) == level_name:
                selected = lvl
                break
        if selected is None:
            raise ValueError(f"LDtk level '{level_name}' not found")
    else:
        selected = levels[0]

    assert isinstance(selected, dict)
    px_wid = int(selected.get("pxWid", 0))
    px_hei = int(selected.get("pxHei", 0))
    layer_instances = selected.get("layerInstances", [])
    if not isinstance(layer_instances, list):
        raise ValueError("LDtk level 'layerInstances' must be a list")

    # Determine base grid dimensions from first tile/intgrid layer.
    width = 0
    height = 0
    tile_size = float(raw.get("defaultGridSize", 32.0))
    discovered_tex = ""
    for li in layer_instances:
        if not isinstance(li, dict):
            continue
        if int(li.get("__cWid", 0)) > 0 and int(li.get("__cHei", 0)) > 0:
            cw = int(li["__cWid"])
            ch = int(li["__cHei"])
            gs = float(li.get("__gridSize", tile_size))
            if width == 0:
                width = cw
                height = ch
                tile_size = gs
        if not discovered_tex and li.get("__tilesetRelPath"):
            discovered_tex = str(li["__tilesetRelPath"])

    if width <= 0 or height <= 0:
        if px_wid > 0 and px_hei > 0 and tile_size > 0.0:
            width = max(1, int(px_wid // int(tile_size)))
            height = max(1, int(px_hei // int(tile_size)))
        else:
            raise ValueError("Unable to determine LDtk level grid dimensions")

    if px_hei <= 0:
        px_hei = int(float(height) * tile_size)

    tileset_tex = tileset_tex_override if tileset_tex_override is not None else discovered_tex

    solid_tiles: Set[int] = set()
    tile_flags: Dict[int, int] = {}
    layers: List[ImportedLayer] = []
    objects: List[ImportedObject] = []

    # LDtk stores top layer first; reverse so layers render bottom-to-top.
    z_cursor = 0.0
    for li in reversed(layer_instances):
        if not isinstance(li, dict):
            continue
        ltype = str(li.get("__type", ""))
        lname = str(li.get("__identifier", f"layer_{len(layers)}"))
        lvis = bool(li.get("visible", True))
        lox = float(li.get("__pxTotalOffsetX", 0.0))
        loy = -float(li.get("__pxTotalOffsetY", 0.0))
        gs = float(li.get("__gridSize", tile_size)) or tile_size

        if ltype == "IntGrid" or (li.get("intGridCsv") and not li.get("gridTiles")):
            csv = li.get("intGridCsv", [])
            grid = [-1] * (width * height)
            for ty in range(height):
                ey = height - 1 - ty
                for ex in range(width):
                    src_idx = ty * width + ex
                    if src_idx < len(csv):
                        val = int(csv[src_idx])
                        if val > 0:
                            tid = val - 1
                            grid[ey * width + ex] = tid
                            solid_tiles.add(tid)
                            tile_flags[tid] = tile_flags.get(tid, FLAG_NONE) | FLAG_SOLID
            layers.append(
                ImportedLayer(
                    name=lname,
                    tiles=grid,
                    offset=(lox, loy),
                    z_order=z_cursor,
                    visible=lvis,
                    collidable=True,
                )
            )
            z_cursor += 1.0

        elif ltype in ("Tiles", "AutoLayer"):
            tile_list = li.get("gridTiles") or li.get("autoLayerTiles") or []
            grid = [-1] * (width * height)
            for t in tile_list:
                if not isinstance(t, dict):
                    continue
                px = t.get("px", [0, 0])
                tx = int(float(px[0]) // gs)
                ty = int(float(px[1]) // gs)
                if 0 <= tx < width and 0 <= ty < height:
                    ey = height - 1 - ty
                    grid[ey * width + tx] = max(0, int(t.get("t", 0)))
            layers.append(
                ImportedLayer(
                    name=lname,
                    tiles=grid,
                    offset=(lox, loy),
                    z_order=z_cursor,
                    visible=lvis,
                    collidable=(ltype == "AutoLayer"),
                )
            )
            z_cursor += 1.0

        elif ltype == "Entities":
            ents = li.get("entityInstances", [])
            if isinstance(ents, list):
                for ent in ents:
                    if not isinstance(ent, dict):
                        continue
                    tag = str(ent.get("__identifier", "Entity"))
                    px = ent.get("px", [0, 0])
                    pivot = ent.get("__pivot", [0.5, 0.5])
                    ew = float(ent.get("width", 0.0))
                    eh = float(ent.get("height", 0.0))
                    left_x = float(px[0]) - float(pivot[0]) * ew
                    top_y = float(px[1]) - float(pivot[1]) * eh
                    engine_y = float(px_hei) - top_y - eh
                    objects.append(
                        ImportedObject(
                            tag=tag,
                            x=left_x,
                            y=engine_y,
                            width=max(0.0, ew),
                            height=max(0.0, eh),
                            is_trigger=False,
                        )
                    )

    return ImportedMap(
        width=width,
        height=height,
        tile_size=tile_size,
        tileset_tex=tileset_tex,
        tileset_columns=1,
        tileset_rows=1,
        solid_tiles=solid_tiles,
        tile_flags=tile_flags,
        layers=layers,
        objects=objects,
    )


def render_imported_scene(imported: ImportedMap) -> str:
    """Renders an ImportedMap into SceneSerializer::Load compatible key=value text."""
    entries: List[Tuple[str, str]] = [("count", str(1 + len(imported.objects)))]

    p = "e0."
    entries.append((p + "tag", "Tilemap"))
    entries.append((p + "parent", "-1"))
    entries.append((p + "has_tf", "true"))
    entries.append((p + "px", "0"))
    entries.append((p + "py", "0"))
    entries.append((p + "sx", "1"))
    entries.append((p + "sy", "1"))
    entries.append((p + "rot", "0"))

    entries.append((p + "has_tm", "true"))
    entries.append((p + "tm.ox", "0"))
    entries.append((p + "tm.oy", "0"))
    entries.append((p + "tm.vis", "true"))
    entries.append((p + "tm.clayer", str(DEFAULT_LAYER)))
    entries.append((p + "tm.cmask", str(DEFAULT_MASK)))
    entries.append((p + "tm.w", str(imported.width)))
    entries.append((p + "tm.h", str(imported.height)))
    entries.append((p + "tm.ts", format_float(imported.tile_size)))
    entries.append((p + "tm.cols", str(imported.tileset_columns)))
    entries.append((p + "tm.rows", str(imported.tileset_rows)))
    if imported.tileset_tex:
        entries.append((p + "tm.tex", imported.tileset_tex))

    solid_csv = ",".join(str(t) for t in sorted(imported.solid_tiles))
    flags_csv = ",".join(f"{tid}:{mask}" for tid, mask in sorted(imported.tile_flags.items()))
    entries.append((p + "tm.solid", solid_csv))
    entries.append((p + "tm.flags", flags_csv))
    entries.append((p + "tm.colors", ""))

    if imported.layers:
        base_tiles = imported.layers[0].tiles
    else:
        base_tiles = [-1] * (imported.width * imported.height)
    entries.append((p + "tm.tiles", ",".join(str(t) for t in base_tiles)))

    entries.append((p + "tm.lcount", str(len(imported.layers))))
    for li, layer in enumerate(imported.layers):
        lp = f"{p}tm.l{li}."
        entries.append((lp + "name", layer.name))
        entries.append((lp + "ox", format_float(layer.offset[0])))
        entries.append((lp + "oy", format_float(layer.offset[1])))
        entries.append((lp + "z", format_float(layer.z_order)))
        entries.append((lp + "vis", format_bool(layer.visible)))
        entries.append((lp + "col", format_bool(layer.collidable)))
        entries.append((lp + "clayer", str(DEFAULT_LAYER)))
        entries.append((lp + "cmask", str(DEFAULT_MASK)))
        entries.append((lp + "tiles", ",".join(str(t) for t in layer.tiles)))

    for oi, obj in enumerate(imported.objects, start=1):
        op = f"e{oi}."
        entries.append((op + "tag", obj.tag))
        entries.append((op + "parent", "-1"))
        entries.append((op + "has_tf", "true"))
        entries.append((op + "px", format_float(obj.x)))
        entries.append((op + "py", format_float(obj.y)))
        entries.append((op + "sx", "1"))
        entries.append((op + "sy", "1"))
        entries.append((op + "rot", "0"))
        if obj.width > 0.0 and obj.height > 0.0:
            entries.append((op + "has_bc", "true"))
            entries.append((op + "cw", format_float(obj.width)))
            entries.append((op + "ch", format_float(obj.height)))
            entries.append((op + "cox", "0"))
            entries.append((op + "coy", "0"))
            entries.append((op + "trig", format_bool(obj.is_trigger)))
            entries.append((op + "oneway", "false"))
            entries.append((op + "clayer", str(DEFAULT_LAYER)))
            entries.append((op + "cmask", str(DEFAULT_MASK)))

    return serialize_kv(entries)


def import_map_file(
    input_path: Path,
    level_name: Optional[str] = None,
    tileset_tex_override: Optional[str] = None,
) -> str:
    """Auto-detects Tiled .tmj vs LDtk .ldtk and returns rendered .scene content."""
    raw = json.loads(input_path.read_text(encoding="utf-8"))
    if not isinstance(raw, dict):
        raise ValueError("Map JSON root must be an object")

    if "levels" in raw:
        imported = parse_ldtk_map(
            raw, level_name=level_name, tileset_tex_override=tileset_tex_override
        )
    elif "layers" in raw and ("tilewidth" in raw or "tileheight" in raw):
        imported = parse_tiled_map(raw, tileset_tex_override=tileset_tex_override)
    else:
        raise ValueError("Unrecognized map format (expected Tiled .tmj or LDtk .ldtk JSON)")

    return render_imported_scene(imported)
