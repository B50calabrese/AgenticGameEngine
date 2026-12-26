"""Static anti-footgun linter for downstream AgenticGameEngine consumer code (stdlib-only)."""

from pathlib import Path
import re
from typing import Dict, List, Set, Tuple

SOURCE_EXTS: Set[str] = {".h", ".hpp", ".hh", ".c", ".cc", ".cpp", ".cxx"}
SKIP_DIRS: Set[str] = {"build", ".git", "thirdparty", "third_party", "node_modules", "__pycache__"}

DEPRECATED_HEADER_MAP: Dict[str, str] = {
    "engine/core/application.h": "engine/app/application.h",
    "engine/core/asset_manager.h": "engine/assets/asset_manager.h",
    "engine/serialization/scene_serializer.h": "engine/ecs/scene_serializer.h",
    "engine/renderer/buffer.h": "engine/renderer/hal/buffer.h",
    "engine/renderer/camera_2d.h": "engine/ecs/camera_2d_system.h",
    "engine/renderer/color.h": "engine/renderer/draw2d/color.h",
    "engine/renderer/composite_sprite.h": "engine/renderer/sprites/composite_sprite.h",
    "engine/renderer/composite_sprite_renderer.h": "engine/renderer/sprites/composite_sprite_renderer.h",
    "engine/renderer/font.h": "engine/renderer/draw2d/font.h",
    "engine/renderer/framebuffer.h": "engine/renderer/hal/framebuffer.h",
    "engine/renderer/lighting_2d.h": "engine/renderer/effects/lighting_2d.h",
    "engine/renderer/material.h": "engine/renderer/draw2d/material.h",
    "engine/renderer/particle_system.h": "engine/renderer/effects/particle_system.h",
    "engine/renderer/post_processor.h": "engine/renderer/effects/post_processor.h",
    "engine/renderer/primitive_renderer.h": "engine/renderer/draw2d/primitive_renderer.h",
    "engine/renderer/render_command.h": "engine/renderer/hal/render_command.h",
    "engine/renderer/render_queue.h": "engine/renderer/draw2d/render_queue.h",
    "engine/renderer/shader.h": "engine/renderer/hal/shader.h",
    "engine/renderer/socket_rig.h": "engine/renderer/sprites/socket_rig.h",
    "engine/renderer/sprite_animation.h": "engine/renderer/sprites/sprite_animation.h",
    "engine/renderer/texture.h": "engine/renderer/hal/texture.h",
    "engine/renderer/texture_atlas.h": "engine/renderer/sprites/texture_atlas.h",
    "engine/renderer/tilemap.h": "engine/renderer/tilemap/tilemap.h",
    "engine/renderer/tileset.h": "engine/renderer/tilemap/tileset.h",
    "engine/renderer/tileset_loader.h": "engine/renderer/tilemap/tileset_loader.h",
    "engine/renderer/vertex_array.h": "engine/renderer/hal/vertex_array.h",
    "engine/renderer/visual_catalog.h": "engine/renderer/sprites/visual_catalog.h",
}

RE_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
RE_BEGIN_SCENE = re.compile(r"\bBeginScene\s*\(")
RE_END_SCENE = re.compile(r"\bEndSceneAndPresent\s*\(")
RE_RENDER_LIGHTMAP = re.compile(r"\bRenderLightmap\s*\(")
RE_UI_RAW_MOUSE = re.compile(r"\bBeginFrame\s*\([^;]*\bGetMousePosition\s*\(")
RE_VIEW_EACH = re.compile(r"\.Each\s*\(")
RE_DESTROY_ENTITY = re.compile(r"\bDestroyEntity\s*\(")


def _strip_comments_preserve_lines(text: str) -> List[str]:
    out: List[str] = []
    i = 0
    n = len(text)
    in_block = False
    in_line = False
    while i < n:
        ch = text[i]
        nxt = text[i : i + 2]
        if in_block:
            if nxt == "*/":
                in_block = False
                i += 2
            else:
                if ch == "\n":
                    out.append("\n")
                i += 1
            continue
        if in_line:
            if ch == "\n":
                in_line = False
                out.append("\n")
            i += 1
            continue
        if nxt == "/*":
            in_block = True
            i += 2
            continue
        if nxt == "//":
            in_line = True
            i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out).splitlines()


def _iter_source_files(target: Path) -> List[Path]:
    if target.is_file():
        return [target] if target.suffix in SOURCE_EXTS else []
    files: List[Path] = []
    if not target.exists():
        return files
    for path in sorted(target.rglob("*")):
        if not path.is_file() or path.suffix not in SOURCE_EXTS:
            continue
        rel_parts = set(path.relative_to(target).parts[:-1])
        if rel_parts & SKIP_DIRS:
            continue
        files.append(path)
    return files


def scan_file(path: Path, display_path: str) -> List[Dict[str, object]]:
    lines = _strip_comments_preserve_lines(path.read_text(encoding="utf-8", errors="replace"))
    diagnostics: List[Dict[str, object]] = []

    in_post_scene = False
    brace_depth = 0
    each_depth_stack: List[Tuple[int, bool]] = []  # (entry_depth, opened_brace)
    pending_each = False

    for line_no, line in enumerate(lines, start=1):
        inc = RE_INCLUDE.match(line)
        if inc:
            header = inc.group(1).replace("\\", "/")
            if header in DEPRECATED_HEADER_MAP:
                diagnostics.append(
                    {
                        "file": display_path,
                        "line": line_no,
                        "rule": "deprecated-header",
                        "severity": "error",
                        "message": f"Deprecated forwarding header '{header}' included (removed in 0.3.0).",
                        "fix": f"Include '{DEPRECATED_HEADER_MAP[header]}' instead.",
                    }
                )

        if RE_BEGIN_SCENE.search(line):
            in_post_scene = True
        if in_post_scene and RE_RENDER_LIGHTMAP.search(line):
            diagnostics.append(
                {
                    "file": display_path,
                    "line": line_no,
                    "rule": "lightmap-inside-postprocess",
                    "severity": "error",
                    "message": "RenderLightmap() called inside PostProcessor::BeginScene() scope (unbinds scene FBO).",
                    "fix": "Move RenderLightmap() before PostProcessor::BeginScene().",
                }
            )
        if RE_END_SCENE.search(line):
            in_post_scene = False

        if RE_UI_RAW_MOUSE.search(line):
            diagnostics.append(
                {
                    "file": display_path,
                    "line": line_no,
                    "rule": "ui-raw-mouse",
                    "severity": "error",
                    "message": "UIContext::BeginFrame() called with raw top-left Input::GetMousePosition().",
                    "fix": "Pass Application::GetVirtualMousePosition() or Input::GetMousePositionBottomLeft(h).",
                }
            )

        if RE_VIEW_EACH.search(line):
            pending_each = True

        # Process braces character-by-character on this line
        if each_depth_stack and RE_DESTROY_ENTITY.search(line):
            diagnostics.append(
                {
                    "file": display_path,
                    "line": line_no,
                    "rule": "destroy-inside-view-each",
                    "severity": "error",
                    "message": "DestroyEntity() called inside a View::Each() callback.",
                    "fix": "Call QueueDestroy() inside Each() and FlushDestroyed() after iteration.",
                }
            )
        elif pending_each and "{" in line and RE_DESTROY_ENTITY.search(line):
            diagnostics.append(
                {
                    "file": display_path,
                    "line": line_no,
                    "rule": "destroy-inside-view-each",
                    "severity": "error",
                    "message": "DestroyEntity() called inside a View::Each() callback.",
                    "fix": "Call QueueDestroy() inside Each() and FlushDestroyed() after iteration.",
                }
            )

        for ch in line:
            if ch == "{":
                brace_depth += 1
                if pending_each:
                    each_depth_stack.append((brace_depth, True))
                    pending_each = False
            elif ch == "}":
                while each_depth_stack and brace_depth <= each_depth_stack[-1][0]:
                    each_depth_stack.pop()
                brace_depth = max(0, brace_depth - 1)
                if brace_depth == 0:
                    in_post_scene = False

    return diagnostics


def run_consumer_check(target: Path) -> Dict[str, object]:
    files = _iter_source_files(target)
    diagnostics: List[Dict[str, object]] = []
    for path in files:
        display = path.name if target.is_file() else path.relative_to(target).as_posix()
        diagnostics.extend(scan_file(path, display))

    error_count = sum(1 for d in diagnostics if d["severity"] == "error")
    warning_count = sum(1 for d in diagnostics if d["severity"] == "warning")
    return {
        "target": str(target),
        "files_scanned": len(files),
        "error_count": error_count,
        "warning_count": warning_count,
        "diagnostics": diagnostics,
    }


def format_consumer_check_text(report: Dict[str, object]) -> str:
    lines: List[str] = []
    for diag in report["diagnostics"]:  # type: ignore[index]
        sev = str(diag["severity"]).upper()
        lines.append(
            f"[{sev}] {diag['file']}:{diag['line']} ({diag['rule']}): {diag['message']} Fix: {diag['fix']}"
        )
    status = "PASS" if report["error_count"] == 0 else "FAIL"
    lines.append(
        f"check-consumer {status}: {report['files_scanned']} file(s) scanned, "
        f"{report['error_count']} error(s), {report['warning_count']} warning(s)."
    )
    return "\n".join(lines) + "\n"
