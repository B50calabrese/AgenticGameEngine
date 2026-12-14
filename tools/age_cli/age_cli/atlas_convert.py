"""Convert sprite-sheet/atlas JSON manifests into .scene, C++, or UV JSON."""

from dataclasses import dataclass, field
import json
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from .kv_format import format_bool, format_float, serialize_kv


@dataclass
class FrameDef:
    uv_min: Tuple[float, float]
    uv_max: Tuple[float, float]
    duration: float = 0.0
    event_name: str = ""


@dataclass
class ClipDef:
    name: str
    frame_count: int = 1
    fps: float = 8.0
    loop: bool = True
    row: int = 0
    total_rows: int = 1
    next_clip: str = ""
    flip_x: bool = False
    flip_y: bool = False
    emit_unnamed_frame_events: bool = False
    frames: List[FrameDef] = field(default_factory=list)


@dataclass
class AtlasSpec:
    texture: str
    image_width: int
    image_height: int
    origin: str
    sprite_size: Tuple[float, float]
    pivot: Tuple[float, float]
    flip_x: bool
    flip_y: bool
    default_clip: str
    clips: Dict[str, ClipDef]


def pixel_rect_to_uv(
    x: float,
    y: float,
    w: float,
    h: float,
    image_width: int,
    image_height: int,
    origin: str = "top-left",
    half_texel_inset: bool = False,
) -> Tuple[Tuple[float, float], Tuple[float, float]]:
    """Converts a pixel rect into bottom-left OpenGL UV space."""
    if image_width <= 0 or image_height <= 0:
        raise ValueError("image_width and image_height must be > 0 for pixel rects")
    if w <= 0 or h <= 0:
        raise ValueError("Frame rect width and height must be > 0")

    inv_w = 1.0 / float(image_width)
    inv_h = 1.0 / float(image_height)

    u0 = float(x) * inv_w
    u1 = float(x + w) * inv_w
    if origin == "top-left":
        v0 = 1.0 - float(y + h) * inv_h
        v1 = 1.0 - float(y) * inv_h
    elif origin == "bottom-left":
        v0 = float(y) * inv_h
        v1 = float(y + h) * inv_h
    else:
        raise ValueError(f"Unsupported atlas origin '{origin}' (expected 'top-left' or 'bottom-left')")

    if half_texel_inset:
        du = 0.5 * inv_w
        dv = 0.5 * inv_h
        if u1 - u0 > 2.0 * du:
            u0 += du
            u1 -= du
        if v1 - v0 > 2.0 * dv:
            v0 += dv
            v1 -= dv

    u0 = max(0.0, min(1.0, u0))
    u1 = max(u0, min(1.0, u1))
    v0 = max(0.0, min(1.0, v0))
    v1 = max(v0, min(1.0, v1))
    return (u0, v0), (u1, v1)


def _parse_aseprite_manifest(raw: Dict[str, Any], half_texel_inset: bool = False) -> AtlasSpec:
    """Parses an Aseprite JSON export (Array or Hash frames + meta.frameTags)."""
    meta = raw.get("meta")
    if not isinstance(meta, dict):
        raise ValueError("Aseprite manifest must contain a 'meta' object")

    size = meta.get("size", {})
    if not isinstance(size, dict):
        raise ValueError("Aseprite 'meta.size' must be an object with 'w' and 'h'")
    image_width = int(size.get("w", 0))
    image_height = int(size.get("h", 0))
    texture = str(meta.get("image", ""))

    frames_raw = raw.get("frames")
    if isinstance(frames_raw, list):
        frame_items = frames_raw
    elif isinstance(frames_raw, dict):
        frame_items = list(frames_raw.values())
    else:
        raise ValueError("Aseprite 'frames' must be an array or object")

    if not frame_items:
        raise ValueError("Aseprite 'frames' must not be empty")

    all_frames: List[FrameDef] = []
    first_size: Optional[Tuple[float, float]] = None
    for idx, item in enumerate(frame_items):
        if not isinstance(item, dict):
            raise ValueError(f"Aseprite frame[{idx}] must be an object")
        rect = item.get("frame")
        if not isinstance(rect, dict) or not all(k in rect for k in ("x", "y", "w", "h")):
            raise ValueError(f"Aseprite frame[{idx}] requires 'frame' with (x, y, w, h)")
        fw = float(rect["w"])
        fh = float(rect["h"])
        if first_size is None:
            first_size = (fw, fh)
        uv_min, uv_max = pixel_rect_to_uv(
            float(rect["x"]),
            float(rect["y"]),
            fw,
            fh,
            image_width,
            image_height,
            origin="top-left",
            half_texel_inset=half_texel_inset,
        )
        duration_ms = float(item.get("duration", 100.0))
        duration_sec = max(0.0, duration_ms / 1000.0)
        all_frames.append(
            FrameDef(uv_min=uv_min, uv_max=uv_max, duration=duration_sec, event_name="")
        )

    sprite_size = first_size if first_size is not None else (32.0, 32.0)

    clips: Dict[str, ClipDef] = {}
    frame_tags = meta.get("frameTags", [])
    if isinstance(frame_tags, list) and frame_tags:
        default_clip = ""
        for tag in frame_tags:
            if not isinstance(tag, dict):
                raise ValueError("Aseprite 'meta.frameTags' entries must be objects")
            clip_name = str(tag.get("name", "")).strip()
            if not clip_name:
                raise ValueError("Aseprite frameTag entry must have a non-empty 'name'")
            start = int(tag.get("from", 0))
            end = int(tag.get("to", start))
            if start < 0 or end < start or end >= len(all_frames):
                raise ValueError(
                    f"Aseprite frameTag '{clip_name}' range [{start}, {end}] out of bounds for {len(all_frames)} frames"
                )
            indices = list(range(start, end + 1))
            direction = str(tag.get("direction", "forward")).lower()
            if direction == "reverse":
                indices.reverse()
            elif direction == "pingpong":
                if len(indices) > 2:
                    indices = indices + list(reversed(indices[1:-1]))
            elif direction != "forward":
                raise ValueError(
                    f"Unsupported Aseprite frameTag direction '{direction}' on '{clip_name}'"
                )

            clip_frames = [
                FrameDef(
                    uv_min=all_frames[i].uv_min,
                    uv_max=all_frames[i].uv_max,
                    duration=all_frames[i].duration,
                    event_name=all_frames[i].event_name,
                )
                for i in indices
            ]
            avg_dur = sum(f.duration for f in clip_frames) / float(len(clip_frames))
            fps = (1.0 / avg_dur) if avg_dur > 0.0 else 8.0
            clips[clip_name] = ClipDef(
                name=clip_name,
                frame_count=len(clip_frames),
                fps=fps,
                loop=True,
                row=0,
                total_rows=1,
                frames=clip_frames,
            )
            if not default_clip:
                default_clip = clip_name
    else:
        avg_dur = sum(f.duration for f in all_frames) / float(len(all_frames))
        fps = (1.0 / avg_dur) if avg_dur > 0.0 else 8.0
        default_clip = "default"
        clips["default"] = ClipDef(
            name="default",
            frame_count=len(all_frames),
            fps=fps,
            loop=True,
            row=0,
            total_rows=1,
            frames=all_frames,
        )

    return AtlasSpec(
        texture=texture,
        image_width=image_width,
        image_height=image_height,
        origin="top-left",
        sprite_size=sprite_size,
        pivot=(0.5, 0.5),
        flip_x=False,
        flip_y=False,
        default_clip=default_clip,
        clips=clips,
    )


def parse_atlas_manifest(raw: Dict[str, Any], half_texel_inset: bool = False) -> AtlasSpec:
    """Validates and normalizes an atlas or Aseprite JSON dictionary."""
    if not isinstance(raw, dict):
        raise ValueError("Manifest root must be a JSON object")

    if "clips" not in raw and "frames" in raw and "meta" in raw:
        return _parse_aseprite_manifest(raw, half_texel_inset=half_texel_inset)

    clips_raw = raw.get("clips")
    if not isinstance(clips_raw, dict) or not clips_raw:
        raise ValueError("Manifest must contain a non-empty 'clips' object")

    texture = str(raw.get("texture", ""))
    image_width = int(raw.get("image_width", 0))
    image_height = int(raw.get("image_height", 0))
    origin = str(raw.get("origin", "top-left"))

    sprite_size_raw = raw.get("sprite_size", [32.0, 32.0])
    if not isinstance(sprite_size_raw, (list, tuple)) or len(sprite_size_raw) != 2:
        raise ValueError("'sprite_size' must be a 2-element array [w, h]")
    sprite_size = (float(sprite_size_raw[0]), float(sprite_size_raw[1]))

    pivot_raw = raw.get("pivot", [0.5, 0.5])
    if not isinstance(pivot_raw, (list, tuple)) or len(pivot_raw) != 2:
        raise ValueError("'pivot' must be a 2-element array [x, y]")
    pivot = (float(pivot_raw[0]), float(pivot_raw[1]))

    flip_x = bool(raw.get("flip_x", False))
    flip_y = bool(raw.get("flip_y", False))

    clips: Dict[str, ClipDef] = {}
    for clip_name, cdata in clips_raw.items():
        if not isinstance(cdata, dict):
            raise ValueError(f"Clip '{clip_name}' must be an object")

        frames_out: List[FrameDef] = []
        frames_in = cdata.get("frames", [])
        if frames_in:
            if not isinstance(frames_in, list):
                raise ValueError(f"Clip '{clip_name}' 'frames' must be a list")
            for fdata in frames_in:
                if not isinstance(fdata, dict):
                    raise ValueError(f"Frame entry in clip '{clip_name}' must be an object")
                if "uv_min" in fdata and "uv_max" in fdata:
                    uv_min = (float(fdata["uv_min"][0]), float(fdata["uv_min"][1]))
                    uv_max = (float(fdata["uv_max"][0]), float(fdata["uv_max"][1]))
                elif all(k in fdata for k in ("x", "y", "w", "h")):
                    uv_min, uv_max = pixel_rect_to_uv(
                        float(fdata["x"]),
                        float(fdata["y"]),
                        float(fdata["w"]),
                        float(fdata["h"]),
                        image_width,
                        image_height,
                        origin=origin,
                        half_texel_inset=half_texel_inset,
                    )
                else:
                    raise ValueError(
                        f"Frame in clip '{clip_name}' requires either (x, y, w, h) or (uv_min, uv_max)"
                    )
                frames_out.append(
                    FrameDef(
                        uv_min=uv_min,
                        uv_max=uv_max,
                        duration=float(fdata.get("duration", 0.0)),
                        event_name=str(fdata.get("event_name", "")),
                    )
                )

        frame_count = int(cdata.get("frame_count", len(frames_out) if frames_out else 1))
        if frame_count <= 0:
            frame_count = 1
        fps = float(cdata.get("fps", 8.0))
        loop = bool(cdata.get("loop", True))
        row = int(cdata.get("row", 0))
        total_rows = int(cdata.get("total_rows", 1))
        next_clip = str(cdata.get("next_clip", ""))
        c_flip_x = bool(cdata.get("flip_x", False))
        c_flip_y = bool(cdata.get("flip_y", False))
        emit_unnamed = bool(cdata.get("emit_unnamed_frame_events", False))

        clips[str(clip_name)] = ClipDef(
            name=str(clip_name),
            frame_count=frame_count,
            fps=fps,
            loop=loop,
            row=row,
            total_rows=total_rows,
            next_clip=next_clip,
            flip_x=c_flip_x,
            flip_y=c_flip_y,
            emit_unnamed_frame_events=emit_unnamed,
            frames=frames_out,
        )

    default_clip = str(raw.get("default_clip", ""))
    if not default_clip or default_clip not in clips:
        default_clip = sorted(clips.keys())[0]

    return AtlasSpec(
        texture=texture,
        image_width=image_width,
        image_height=image_height,
        origin=origin,
        sprite_size=sprite_size,
        pivot=pivot,
        flip_x=flip_x,
        flip_y=flip_y,
        default_clip=default_clip,
        clips=clips,
    )


def _append_animation_kv(entries: List[Tuple[str, str]], prefix: str, clip: ClipDef) -> None:
    entries.append((prefix + "fc", str(clip.frame_count)))
    entries.append((prefix + "fps", format_float(clip.fps)))
    entries.append((prefix + "loop", format_bool(clip.loop)))
    entries.append((prefix + "row", str(clip.row)))
    entries.append((prefix + "rows", str(clip.total_rows)))
    if clip.next_clip:
        entries.append((prefix + "next", clip.next_clip))
    entries.append((prefix + "fx", format_bool(clip.flip_x)))
    entries.append((prefix + "fy", format_bool(clip.flip_y)))
    entries.append((prefix + "emit", format_bool(clip.emit_unnamed_frame_events)))
    entries.append((prefix + "fcount", str(len(clip.frames))))
    for i, frame in enumerate(clip.frames):
        fp = f"{prefix}f{i}."
        entries.append((fp + "u0", format_float(frame.uv_min[0])))
        entries.append((fp + "v0", format_float(frame.uv_min[1])))
        entries.append((fp + "u1", format_float(frame.uv_max[0])))
        entries.append((fp + "v1", format_float(frame.uv_max[1])))
        entries.append((fp + "dur", format_float(frame.duration)))
        if frame.event_name:
            entries.append((fp + "ev", frame.event_name))


def render_scene_snippet(
    spec: AtlasSpec,
    entity_index: int = 0,
    standalone: bool = False,
    tag: str = "Sprite",
) -> str:
    """Renders SaveState key=value lines matching SceneSerializer::Load."""
    p = f"e{entity_index}."
    entries: List[Tuple[str, str]] = []
    if standalone:
        entries.append(("count", "1"))
        entries.append((p + "tag", tag))
        entries.append((p + "parent", "-1"))
        entries.append((p + "has_tf", "true"))
        entries.append((p + "px", "0"))
        entries.append((p + "py", "0"))
        entries.append((p + "sx", "1"))
        entries.append((p + "sy", "1"))
        entries.append((p + "rot", "0"))

    active = spec.clips[spec.default_clip]
    entries.append((p + "has_sp", "true"))
    entries.append((p + "sw", format_float(spec.sprite_size[0])))
    entries.append((p + "sh", format_float(spec.sprite_size[1])))
    entries.append((p + "cr", "1"))
    entries.append((p + "cg", "1"))
    entries.append((p + "cb", "1"))
    entries.append((p + "ca", "1"))
    if spec.texture:
        entries.append((p + "tex", spec.texture))
    entries.append((p + "af", str(active.frame_count)))
    entries.append((p + "afps", format_float(active.fps)))
    entries.append((p + "fx", format_bool(spec.flip_x)))
    entries.append((p + "fy", format_bool(spec.flip_y)))
    entries.append((p + "pivx", format_float(spec.pivot[0])))
    entries.append((p + "pivy", format_float(spec.pivot[1])))
    entries.append((p + "cur_clip", spec.default_clip))

    _append_animation_kv(entries, p + "anim.", active)

    sorted_names = sorted(spec.clips.keys())
    entries.append((p + "clip_count", str(len(sorted_names))))
    for ci, name in enumerate(sorted_names):
        cp = f"{p}c{ci}."
        entries.append((cp + "name", name))
        _append_animation_kv(entries, cp, spec.clips[name])

    return serialize_kv(entries)


def _cpp_str(text: str) -> str:
    escaped = text.replace("\\", "\\\\").replace('"', '\\"')
    return f'"{escaped}"'


def _cpp_bool(val: bool) -> str:
    return "true" if val else "false"


def _emit_cpp_clip(var_name: str, clip: ClipDef) -> List[str]:
    lines = [
        f"  engine::renderer::SpriteAnimation {var_name};",
        f"  {var_name}.frame_count = {clip.frame_count};",
        f"  {var_name}.fps = {format_float(clip.fps)}f;",
        f"  {var_name}.loop = {_cpp_bool(clip.loop)};",
        f"  {var_name}.row = {clip.row};",
        f"  {var_name}.total_rows = {clip.total_rows};",
        f"  {var_name}.flip_x = {_cpp_bool(clip.flip_x)};",
        f"  {var_name}.flip_y = {_cpp_bool(clip.flip_y)};",
        f"  {var_name}.emit_unnamed_frame_events = {_cpp_bool(clip.emit_unnamed_frame_events)};",
    ]
    if clip.next_clip:
        lines.append(f"  {var_name}.next_clip = {_cpp_str(clip.next_clip)};")
    if clip.frames:
        lines.append(f"  {var_name}.frames = {{")
        for f in clip.frames:
            u0 = format_float(f.uv_min[0])
            v0 = format_float(f.uv_min[1])
            u1 = format_float(f.uv_max[0])
            v1 = format_float(f.uv_max[1])
            dur = format_float(f.duration)
            ev = _cpp_str(f.event_name)
            lines.append(
                f"      engine::renderer::SpriteFrame{{{{{u0}f, {v0}f}}, {{{u1}f, {v1}f}}, {dur}f, {ev}}},"
            )
        lines.append("  };")
    return lines


def render_cpp_snippet(spec: AtlasSpec) -> str:
    """Emits a C++17 snippet populating engine::ecs::SpriteComponent."""
    lines = [
        "// Generated by age_tool.py atlas-convert",
        "// Requires: engine/core/asset_manager.h, engine/ecs/components.h, engine/renderer/sprite_animation.h",
        "{",
        "  engine::ecs::SpriteComponent sprite;",
        f"  sprite.size = {{{format_float(spec.sprite_size[0])}f, {format_float(spec.sprite_size[1])}f}};",
        f"  sprite.pivot = {{{format_float(spec.pivot[0])}f, {format_float(spec.pivot[1])}f}};",
        f"  sprite.flip_x = {_cpp_bool(spec.flip_x)};",
        f"  sprite.flip_y = {_cpp_bool(spec.flip_y)};",
    ]
    if spec.texture:
        lines.append(
            f"  sprite.texture = engine::core::AssetManager::GetTexture({_cpp_str(spec.texture)});"
        )
    lines.append(f"  sprite.current_clip = {_cpp_str(spec.default_clip)};")
    lines.append("")

    for idx, name in enumerate(sorted(spec.clips.keys())):
        clip = spec.clips[name]
        var_name = f"clip_{idx}"
        lines.append(f"  // Clip: {name}")
        lines.extend(_emit_cpp_clip(var_name, clip))
        lines.append(f"  sprite.clips[{_cpp_str(name)}] = {var_name};")
        if name == spec.default_clip:
            lines.append(f"  sprite.animation = {var_name};")
        lines.append("")

    lines.append("}")
    return "\n".join(lines) + "\n"


def render_json_output(spec: AtlasSpec) -> str:
    payload = {
        "texture": spec.texture,
        "image_width": spec.image_width,
        "image_height": spec.image_height,
        "origin": spec.origin,
        "sprite_size": [spec.sprite_size[0], spec.sprite_size[1]],
        "pivot": [spec.pivot[0], spec.pivot[1]],
        "flip_x": spec.flip_x,
        "flip_y": spec.flip_y,
        "default_clip": spec.default_clip,
        "clips": {
            name: {
                "frame_count": clip.frame_count,
                "fps": clip.fps,
                "loop": clip.loop,
                "row": clip.row,
                "total_rows": clip.total_rows,
                "next_clip": clip.next_clip,
                "flip_x": clip.flip_x,
                "flip_y": clip.flip_y,
                "emit_unnamed_frame_events": clip.emit_unnamed_frame_events,
                "frames": [
                    {
                        "uv_min": [f.uv_min[0], f.uv_min[1]],
                        "uv_max": [f.uv_max[0], f.uv_max[1]],
                        "duration": f.duration,
                        "event_name": f.event_name,
                    }
                    for f in clip.frames
                ],
            }
            for name, clip in sorted(spec.clips.items())
        },
    }
    return json.dumps(payload, indent=2) + "\n"


def convert_atlas_file(
    manifest_path: Path,
    fmt: str = "scene",
    entity_index: int = 0,
    standalone: bool = False,
    tag: str = "Sprite",
    half_texel_inset: bool = False,
) -> str:
    raw = json.loads(manifest_path.read_text(encoding="utf-8"))
    spec = parse_atlas_manifest(raw, half_texel_inset=half_texel_inset)
    if fmt == "scene":
        return render_scene_snippet(
            spec, entity_index=entity_index, standalone=standalone, tag=tag
        )
    if fmt == "cpp":
        return render_cpp_snippet(spec)
    if fmt == "json":
        return render_json_output(spec)
    raise ValueError(f"Unsupported output format '{fmt}'")
