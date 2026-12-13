"""Validate .age manifests, .scene files, asset references, and Lua scripts."""

from dataclasses import asdict, dataclass
import json
from pathlib import Path
import re
from typing import Any, Dict, List, Optional, Set

from .kv_format import get_bool, get_float, get_int, get_string, parse_kv_file, split_int_vector

MAX_SERIALIZED_ENTITIES = 100000

RE_OLD_ON_UPDATE = re.compile(r"function\s+on_update\s*\(\s*entity_id\b")
RE_FIND_ENTITY_ZERO_LHS = re.compile(r"engine\.find_entity\s*\([^)]*\)\s*(?:==|~=)\s*0\b")
RE_FIND_ENTITY_ZERO_RHS = re.compile(r"\b0\s*(?:==|~=)\s*engine\.find_entity\s*\([^)]*\)")


@dataclass
class Diagnostic:
    severity: str  # "ERROR" | "WARN"
    file: str
    code: str
    message: str

    def to_dict(self) -> Dict[str, str]:
        return asdict(self)


def resolve_asset_path(
    asset_path: str, asset_root: Optional[Path], target_dir: Path
) -> Optional[Path]:
    """Resolves asset_path against asset_root, target_dir, or cwd."""
    if not asset_path:
        return None
    candidate = Path(asset_path)
    if candidate.is_absolute():
        return candidate if candidate.exists() else None

    search_roots: List[Path] = []
    if asset_root is not None:
        search_roots.append(asset_root)
    search_roots.append(target_dir)
    search_roots.append(Path.cwd())

    for root in search_roots:
        resolved = root / candidate
        if resolved.exists():
            return resolved
    return None


def lint_lua_file(
    lua_path: Path, diagnostics: List[Diagnostic], linted_cache: Set[Path]
) -> None:
    resolved = lua_path.resolve()
    if resolved in linted_cache:
        return
    linted_cache.add(resolved)

    text = lua_path.read_text(encoding="utf-8", errors="replace")
    if RE_OLD_ON_UPDATE.search(text):
        diagnostics.append(
            Diagnostic(
                severity="WARN",
                file=str(lua_path),
                code="LUA_DEPRECATED_ON_UPDATE",
                message="Deprecated `function on_update(entity_id, dt)` signature; use `function on_update(dt)` (entity_id is in _ENV).",
            )
        )
    if RE_FIND_ENTITY_ZERO_LHS.search(text) or RE_FIND_ENTITY_ZERO_RHS.search(text):
        diagnostics.append(
            Diagnostic(
                severity="WARN",
                file=str(lua_path),
                code="LUA_FIND_ENTITY_ZERO",
                message="`engine.find_entity(tag)` returns `nil` when not found, not `0`.",
            )
        )


def _check_anim_frames_uvs(
    entries: Dict[str, str],
    prefix: str,
    scene_str: str,
    entity_idx: int,
    diagnostics: List[Diagnostic],
) -> None:
    fcount = get_int(entries, prefix + "fcount", 0)
    for fi in range(max(0, fcount)):
        fp = f"{prefix}f{fi}."
        u0 = get_float(entries, fp + "u0", 0.0)
        v0 = get_float(entries, fp + "v0", 0.0)
        u1 = get_float(entries, fp + "u1", 1.0)
        v1 = get_float(entries, fp + "v1", 1.0)
        if not (0.0 <= u0 <= 1.0 and 0.0 <= v0 <= 1.0 and 0.0 <= u1 <= 1.0 and 0.0 <= v1 <= 1.0):
            diagnostics.append(
                Diagnostic(
                    severity="ERROR",
                    file=scene_str,
                    code="SPRITE_UV_RANGE",
                    message=f"e{entity_idx} frame {fp} has UV outside [0.0, 1.0]: ({u0}, {v0})..({u1}, {v1})",
                )
            )
        if u0 > u1 or v0 > v1:
            diagnostics.append(
                Diagnostic(
                    severity="ERROR",
                    file=scene_str,
                    code="SPRITE_UV_INVERTED",
                    message=f"e{entity_idx} frame {fp} has inverted UV bounds: u0={u0}, u1={u1}, v0={v0}, v1={v1}",
                )
            )


def validate_scene_file(
    scene_path: Path,
    asset_root: Optional[Path],
    diagnostics: List[Diagnostic],
    linted_lua: Set[Path],
) -> None:
    scene_str = str(scene_path)
    if not scene_path.exists():
        diagnostics.append(
            Diagnostic("ERROR", scene_str, "SCENE_MISSING", f"Scene file does not exist: {scene_str}")
        )
        return

    entries = parse_kv_file(scene_path)
    if "count" not in entries:
        diagnostics.append(
            Diagnostic("ERROR", scene_str, "SCENE_MISSING_COUNT", "Missing required `count` key in .scene file.")
        )
        return

    try:
        count = int(entries["count"].strip())
    except ValueError:
        diagnostics.append(
            Diagnostic("ERROR", scene_str, "SCENE_INVALID_COUNT", f"Invalid integer `count`: '{entries['count']}'")
        )
        return

    if count < 0 or count > MAX_SERIALIZED_ENTITIES:
        diagnostics.append(
            Diagnostic(
                "ERROR",
                scene_str,
                "SCENE_COUNT_RANGE",
                f"`count` ({count}) must be in [0, {MAX_SERIALIZED_ENTITIES}].",
            )
        )
        return

    parents: List[int] = []
    target_dir = scene_path.parent

    for i in range(count):
        p = f"e{i}."
        parent_idx = get_int(entries, p + "parent", -1)
        parents.append(parent_idx)
        if parent_idx == i:
            diagnostics.append(
                Diagnostic("ERROR", scene_str, "HIERARCHY_SELF_PARENT", f"Entity e{i} cannot parent itself.")
            )
        elif parent_idx < -1 or parent_idx >= count:
            diagnostics.append(
                Diagnostic(
                    "ERROR",
                    scene_str,
                    "HIERARCHY_INVALID_PARENT",
                    f"Entity e{i} has out-of-range parent index {parent_idx} (count={count}).",
                )
            )

        if get_bool(entries, p + "has_cam", False):
            cam_target = get_int(entries, p + "cam.target", -1)
            if cam_target < -1 or cam_target >= count:
                diagnostics.append(
                    Diagnostic(
                        "ERROR",
                        scene_str,
                        "CAMERA_INVALID_TARGET",
                        f"Entity e{i} cam.target={cam_target} is out of range [-1, {count - 1}].",
                    )
                )

        if get_bool(entries, p + "has_sp", False):
            tex = get_string(entries, p + "tex", "")
            if tex and resolve_asset_path(tex, asset_root, target_dir) is None:
                diagnostics.append(
                    Diagnostic(
                        "ERROR",
                        scene_str,
                        "MISSING_TEXTURE",
                        f"Entity e{i} texture not found: '{tex}'",
                    )
                )

            _check_anim_frames_uvs(entries, p + "anim.", scene_str, i, diagnostics)

            clip_count = get_int(entries, p + "clip_count", 0)
            if clip_count > 0:
                clip_names: Set[str] = set()
                next_clips: List[tuple] = []
                for ci in range(clip_count):
                    cp = f"{p}c{ci}."
                    cname = get_string(entries, cp + "name", "")
                    if cname:
                        clip_names.add(cname)
                    next_name = get_string(entries, cp + "next", "")
                    if next_name:
                        next_clips.append((cname or f"c{ci}", next_name))
                    _check_anim_frames_uvs(entries, cp, scene_str, i, diagnostics)

                cur_clip = get_string(entries, p + "cur_clip", "")
                if cur_clip and cur_clip not in clip_names:
                    diagnostics.append(
                        Diagnostic(
                            "WARN",
                            scene_str,
                            "SPRITE_UNKNOWN_CUR_CLIP",
                            f"Entity e{i} cur_clip='{cur_clip}' not found in clips ({sorted(clip_names)}).",
                        )
                    )
                for src_clip, next_name in next_clips:
                    if next_name not in clip_names:
                        diagnostics.append(
                            Diagnostic(
                                "WARN",
                                scene_str,
                                "SPRITE_UNKNOWN_NEXT_CLIP",
                                f"Entity e{i} clip '{src_clip}' next_clip='{next_name}' not found in clips.",
                            )
                        )

        if get_bool(entries, p + "has_sc", False):
            script = get_string(entries, p + "script", "")
            if not script:
                diagnostics.append(
                    Diagnostic("ERROR", scene_str, "EMPTY_SCRIPT_PATH", f"Entity e{i} has_sc=true with empty script path.")
                )
            else:
                resolved_script = resolve_asset_path(script, asset_root, target_dir)
                if resolved_script is None:
                    diagnostics.append(
                        Diagnostic(
                            "ERROR",
                            scene_str,
                            "MISSING_SCRIPT",
                            f"Entity e{i} script not found: '{script}'",
                        )
                    )
                else:
                    lint_lua_file(resolved_script, diagnostics, linted_lua)

        if get_bool(entries, p + "has_au", False):
            sound = get_string(entries, p + "sound", "")
            if sound and resolve_asset_path(sound, asset_root, target_dir) is None:
                diagnostics.append(
                    Diagnostic(
                        "WARN",
                        scene_str,
                        "MISSING_AUDIO",
                        f"Entity e{i} audio file not found (engine will synthesize WAV fallback): '{sound}'",
                    )
                )

        if get_bool(entries, p + "has_tm", False):
            tm_tex = get_string(entries, p + "tm.tex", "")
            if tm_tex and resolve_asset_path(tm_tex, asset_root, target_dir) is None:
                diagnostics.append(
                    Diagnostic(
                        "ERROR",
                        scene_str,
                        "MISSING_TILEMAP_TEXTURE",
                        f"Entity e{i} tilemap texture not found: '{tm_tex}'",
                    )
                )

            w = get_int(entries, p + "tm.w", 0)
            h = get_int(entries, p + "tm.h", 0)
            ts = get_float(entries, p + "tm.ts", 32.0)
            if w <= 0 or h <= 0 or ts <= 0.0:
                diagnostics.append(
                    Diagnostic(
                        "ERROR",
                        scene_str,
                        "TILEMAP_INVALID_DIMS",
                        f"Entity e{i} tilemap requires tm.w > 0, tm.h > 0, tm.ts > 0 (got {w}x{h} @ {ts}).",
                    )
                )
            else:
                expected_cells = w * h
                lcount = get_int(entries, p + "tm.lcount", 0)
                if lcount == 0:
                    base_tiles = split_int_vector(get_string(entries, p + "tm.tiles", ""))
                    if len(base_tiles) != expected_cells:
                        diagnostics.append(
                            Diagnostic(
                                "ERROR",
                                scene_str,
                                "TILEMAP_GRID_MISMATCH",
                                f"Entity e{i} tm.tiles count ({len(base_tiles)}) != tm.w*tm.h ({expected_cells}).",
                            )
                        )
                else:
                    for li in range(lcount):
                        lp = f"{p}tm.l{li}."
                        ltiles = split_int_vector(get_string(entries, lp + "tiles", ""))
                        if len(ltiles) != expected_cells:
                            diagnostics.append(
                                Diagnostic(
                                    "ERROR",
                                    scene_str,
                                    "TILEMAP_LAYER_MISMATCH",
                                    f"Entity e{i} layer {li} tile count ({len(ltiles)}) != tm.w*tm.h ({expected_cells}).",
                                )
                            )

    # Parent cycle detection (states: 0=unvisited, 1=visiting, 2=done)
    visit_state = [0] * count
    reported_cycles: Set[int] = set()
    for start in range(count):
        if visit_state[start] != 0:
            continue
        cur = start
        trail: List[int] = []
        while 0 <= cur < count and visit_state[cur] == 0:
            visit_state[cur] = 1
            trail.append(cur)
            nxt = parents[cur]
            if nxt == cur or nxt < 0 or nxt >= count:
                cur = -1
                break
            cur = nxt
        if 0 <= cur < count and visit_state[cur] == 1 and cur not in reported_cycles:
            reported_cycles.add(cur)
            diagnostics.append(
                Diagnostic(
                    "ERROR",
                    scene_str,
                    "HIERARCHY_CYCLE",
                    f"Hierarchy cycle detected involving entity e{cur}.",
                )
            )
        for node in trail:
            visit_state[node] = 2


def validate_manifest_file(
    manifest_path: Path,
    asset_root: Optional[Path],
    diagnostics: List[Diagnostic],
    linted_lua: Set[Path],
    validated_scenes: Set[Path],
) -> None:
    mstr = str(manifest_path)
    entries = parse_kv_file(manifest_path)
    name = get_string(entries, "name", "")
    if not name.strip():
        diagnostics.append(
            Diagnostic("ERROR", mstr, "MANIFEST_EMPTY_NAME", "Manifest `name` must be non-empty.")
        )

    scene_count = get_int(entries, "scene_count", -1)
    if scene_count < 0:
        diagnostics.append(
            Diagnostic("ERROR", mstr, "MANIFEST_INVALID_COUNT", "Manifest `scene_count` must be >= 0.")
        )
        scene_count = 0

    listed_scenes: List[str] = []
    for i in range(scene_count):
        sc = get_string(entries, f"scene_{i}", "")
        if sc:
            listed_scenes.append(sc)
            resolved = resolve_asset_path(sc, asset_root, manifest_path.parent)
            if resolved is None:
                diagnostics.append(
                    Diagnostic("ERROR", mstr, "MANIFEST_MISSING_SCENE", f"Listed scene_{i} not found: '{sc}'")
                )
            elif resolved.resolve() not in validated_scenes:
                validated_scenes.add(resolved.resolve())
                validate_scene_file(resolved, asset_root, diagnostics, linted_lua)

    start_scene = get_string(entries, "start_scene", "")
    if not start_scene:
        diagnostics.append(
            Diagnostic("ERROR", mstr, "MANIFEST_EMPTY_START_SCENE", "Manifest `start_scene` is empty.")
        )
    else:
        resolved_start = resolve_asset_path(start_scene, asset_root, manifest_path.parent)
        if resolved_start is None:
            diagnostics.append(
                Diagnostic("ERROR", mstr, "MANIFEST_MISSING_START_SCENE", f"start_scene not found: '{start_scene}'")
            )
        elif resolved_start.resolve() not in validated_scenes:
            validated_scenes.add(resolved_start.resolve())
            validate_scene_file(resolved_start, asset_root, diagnostics, linted_lua)
        if listed_scenes and start_scene not in listed_scenes:
            diagnostics.append(
                Diagnostic(
                    "WARN",
                    mstr,
                    "MANIFEST_START_NOT_LISTED",
                    f"start_scene '{start_scene}' is not listed in scene_0..scene_{scene_count - 1}.",
                )
            )


def run_validation(
    target: Path,
    asset_root: Optional[Path] = None,
) -> Dict[str, Any]:
    diagnostics: List[Diagnostic] = []
    linted_lua: Set[Path] = set()
    validated_scenes: Set[Path] = set()
    checked_files: List[str] = []

    if not target.exists():
        diagnostics.append(
            Diagnostic("ERROR", str(target), "TARGET_NOT_FOUND", f"Target path does not exist: {target}")
        )
    elif target.is_dir():
        manifests = sorted(target.rglob("*.age"))
        scenes = sorted(target.rglob("*.scene"))
        for m in manifests:
            checked_files.append(str(m))
            validate_manifest_file(m, asset_root, diagnostics, linted_lua, validated_scenes)
        for s in scenes:
            if s.resolve() not in validated_scenes:
                checked_files.append(str(s))
                validated_scenes.add(s.resolve())
                validate_scene_file(s, asset_root, diagnostics, linted_lua)
    elif target.suffix == ".age":
        checked_files.append(str(target))
        validate_manifest_file(target, asset_root, diagnostics, linted_lua, validated_scenes)
    else:
        checked_files.append(str(target))
        validated_scenes.add(target.resolve())
        validate_scene_file(target, asset_root, diagnostics, linted_lua)

    errors = sum(1 for d in diagnostics if d.severity == "ERROR")
    warnings = sum(1 for d in diagnostics if d.severity == "WARN")
    return {
        "target": str(target),
        "checked_files": checked_files,
        "error_count": errors,
        "warning_count": warnings,
        "diagnostics": [d.to_dict() for d in diagnostics],
    }


def format_validation_text(report: Dict[str, Any]) -> str:
    lines: List[str] = [
        f"Validation report for {report['target']} "
        f"(errors={report['error_count']}, warnings={report['warning_count']})"
    ]
    for d in report["diagnostics"]:
        lines.append(f"  [{d['severity']}] {d['file']} ({d['code']}): {d['message']}")
    if not report["diagnostics"]:
        lines.append("  OK: no issues found.")
    return "\n".join(lines) + "\n"
