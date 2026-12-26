#!/usr/bin/env python3
"""Validate internal Markdown links, stale API tokens, and documented public symbols."""

import argparse
from pathlib import Path
import re
import subprocess
import sys
from typing import Dict, List, Set, Tuple

REPO_ROOT = Path(__file__).resolve().parents[1]

RE_MD_LINK = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")
RE_INLINE_CODE = re.compile(r"`[^`]*`")
RE_FENCE = re.compile(r"^\s*```")

HEADER_SYMBOL_CHECKS: Dict[str, List[str]] = {
    "include/engine/app/application.h": [
        "AppConfig",
        "Application",
        "ParseMaxFrames",
        "OnFixedUpdate",
        "EnableSceneManager",
        "AttachSceneManager",
        "GetFixedInterpolationAlpha",
    ],
    "include/engine/core/timestep.h": [
        "Timestep",
        "FixedTimestepAccumulator",
        "ClampFrameDt",
        "GetAlpha",
    ],
    "include/engine/core/scene.h": [
        "Scene",
        "SceneManager",
        "OnFixedUpdate",
        "FixedUpdate",
        "Shutdown",
        "HasScene",
    ],
    "include/engine/assets/asset_manager.h": [
        "SetAssetRoot",
        "ResolvePath",
        "GetTexture",
        "GetFont",
    ],
    "include/engine/input/input.h": [
        "GetMousePosition",
        "GetMousePositionBottomLeft",
        "SetMouseCaptured",
        "IsMouseCaptured",
        "GetMouseDelta",
        "BindAction",
        "BindActionGamepad",
        "IsGamepadConnected",
        "GetGamepadAxis",
        "SetSimulatedKeyState",
    ],
    "include/engine/renderer/draw2d/material.h": [
        "MaterialPreset",
        "HitFlash",
        "Material2D",
        "CreatePreset",
        "CreateFromFragmentFile",
        "ReloadIfModified",
    ],
    "include/engine/ecs/particle_system.h": [
        "ParticleEmitterComponent",
        "EmitBurst",
        "ParticleSystem",
    ],
    "include/engine/renderer/effects/particle_system.h": [
        "ParticleEmitterConfig",
    ],
    "include/engine/physics/physics_2d.h": [
        "RaycastHit2D",
        "StepPhysics2D",
        "ResetPhysicsContacts",
        "Raycast2D",
        "OverlapCircle",
        "OverlapBox",
    ],
    "include/engine/ui/ui_context.h": [
        "UIContext",
        "NineSlicePanel",
        "FocusNext",
        "ActivateFocused",
    ],
    "include/engine/debug/dev_console.h": [
        "DevConsole",
        "RegisterCommand",
    ],
    "include/engine/debug/stats_overlay.h": [
        "StatsOverlay",
    ],
    "include/engine/serialization/project_manifest.h": [
        "ProjectManifest",
        "SaveToFile",
        "LoadFromFile",
    ],
    "include/engine/renderer/hal/texture.h": [
        "TextureSpecification",
        "TextureFilter",
        "kNearest",
        "kClampToEdge",
    ],
    "include/engine/renderer/sprites/sprite_animation.h": [
        "SpriteFrame",
        "SpriteAnimation",
    ],
    "include/engine/renderer/sprites/composite_sprite.h": [
        "CompositeSprite",
        "LayerSlot",
        "SlotBindingMode",
    ],
    "include/engine/renderer/sprites/socket_rig.h": [
        "SocketRig",
        "RigRegistry",
        "LoadSocketsFile",
    ],
    "include/engine/renderer/sprites/visual_catalog.h": [
        "VisualCatalog",
        "EquipVisual",
        "EquipVisualByName",
    ],
    "include/engine/renderer/sprites/composite_sprite_renderer.h": [
        "CompositeQuad",
        "AdvanceCompositeAnimation",
        "BuildCompositeDrawList",
        "SubmitCompositeSprite",
    ],
    "include/engine/ecs/composite_sprite_component.h": [
        "CompositeSpriteComponent",
        "CompositeSpriteSystem",
    ],
    "include/engine/renderer/tilemap/tilemap.h": [
        "Tilemap",
        "TileLayer",
        "BakeTilemapColliders",
        "RenderTilemap",
    ],
    "include/engine/renderer/tilemap/tileset.h": [
        "Tileset",
        "TileFlagBits",
        "AutotileRule",
    ],
    "include/engine/renderer/effects/lighting_2d.h": [
        "LightRenderer2D",
        "RenderLightmap",
        "CompositeMultiply",
    ],
    "include/engine/ecs/lighting_2d_system.h": [
        "PointLight2DComponent",
        "CollectLights",
        "Lighting2DSystem",
    ],
    "include/engine/renderer/effects/post_processor.h": [
        "PostProcessor",
        "PostProcessEffect",
        "BeginScene",
        "EndSceneAndPresent",
    ],
    "include/engine/renderer/render25d/camera_3d.h": [
        "Camera3D",
        "GetFlatForward",
        "GetViewProjectionMatrix",
    ],
    "include/engine/renderer/render25d/static_mesh_3d.h": [
        "Vertex3D",
        "FogConfig",
        "StaticMesh3D",
        "AddQuad",
        "Upload",
    ],
    "include/engine/renderer/render25d/billboard_renderer.h": [
        "BillboardMode",
        "BillboardRenderer",
        "ComputeBillboardCorners",
    ],
    "include/engine/ecs/tilemap_component.h": [
        "TilemapComponent",
        "TilemapSystem",
        "SyncAllDirtyColliders",
    ],
    "include/engine/ecs/entity.h": [
        "EntityId",
        "kNullEntity",
    ],
    "include/engine/audio/audio_engine.h": [
        "AudioEngine",
        "SoundHandle",
        "LoadSound",
        "PlaySfx",
    ],
    "include/engine/serialization/save_state.h": [
        "SaveState",
        "SetUint32",
        "GetUint32",
    ],
    "include/engine/ecs/scene_serializer.h": [
        "SceneSerializer",
    ],
    "include/engine/ui/rect.h": [
        "ComputeAnchoredRect",
        "NineSliceBorder",
    ],
}


def collect_markdown_files() -> List[Path]:
    files = [
        REPO_ROOT / "README.md",
        REPO_ROOT / "demos/README.md",
        REPO_ROOT / "tools/age_cli/README.md",
    ]
    for path in sorted((REPO_ROOT / "docs").rglob("*.md")):
        rel = path.relative_to(REPO_ROOT).as_posix()
        if (
            rel.startswith("docs/archive/")
            or rel.startswith("docs/specs/archive/")
            or rel == "docs/specs/TEMPLATE.md"
        ):
            continue
        files.append(path)
    return [f for f in files if f.exists()]


def check_links_and_staleness(
    md_files: List[Path], strict: bool = False
) -> List[str]:
    errors: List[str] = []
    for md_path in md_files:
        rel = md_path.relative_to(REPO_ROOT).as_posix()
        in_history_doc = (
            rel.startswith("docs/specs/")
            or rel.startswith("docs/adr/")
            or rel.startswith("docs/migrations/")
        )
        lines = md_path.read_text(encoding="utf-8").splitlines()
        in_code_block = False

        for line_no, line in enumerate(lines, start=1):
            if RE_FENCE.match(line):
                in_code_block = not in_code_block
                continue

            if not in_code_block:
                line_no_code = RE_INLINE_CODE.sub("", line)
                for match in RE_MD_LINK.finditer(line_no_code):
                    raw_target = match.group(1).strip()
                    if (
                        not raw_target
                        or raw_target.startswith(("http://", "https://", "mailto:", "#"))
                    ):
                        continue
                    target_path_str = raw_target.split("#", 1)[0].strip()
                    if not target_path_str:
                        continue
                    resolved = (md_path.parent / target_path_str).resolve()
                    if not resolved.exists():
                        errors.append(
                            f"[BROKEN_LINK] {rel}:{line_no} -> '{raw_target}'"
                        )

            if in_history_doc:
                continue

            if "engine::kNullEntity" in line:
                errors.append(f"[STALE_TOKEN] {rel}:{line_no} -> engine::kNullEntity")
            if re.search(r"\bEntityID\b", line):
                errors.append(f"[STALE_TOKEN] {rel}:{line_no} -> EntityID")
            if "1x1 white" in line.lower():
                errors.append(f"[STALE_TOKEN] {rel}:{line_no} -> 1x1 white")
            if "on_update(entity_id, dt)" in line:
                low = line.lower()
                if not any(w in low for w in ("never", "deprecated", "stale", "bad", "rule")):
                    errors.append(
                        f"[STALE_TOKEN] {rel}:{line_no} -> on_update(entity_id, dt)"
                    )
            if "/tmp/" in line:
                errors.append(f"[STALE_TOKEN] {rel}:{line_no} -> hardcoded /tmp/ path")
            if strict and "make editor" in line:
                low = line.lower()
                if not any(w in low for w in ("removed", "dropped", "deleted", "stale")):
                    errors.append(f"[STALE_TOKEN] {rel}:{line_no} -> make editor")
            if strict and not rel.startswith("docs/archive/"):
                low = line.lower()
                if not any(
                    w in low
                    for w in (
                        "deprecated",
                        "forwarding",
                        "legacy",
                        "moved",
                        "replacing",
                        "0.1",
                        "0.2.x",
                        "0.3.0",
                    )
                ):
                    if re.search(
                        r"\bengine::core::(?:Application|AppConfig|AssetManager)\b"
                        r"|\bengine::serialization::SceneSerializer\b"
                        r"|\bengine::renderer::(?:Color|Font|Material2D|PrimitiveRenderer|RenderQueue|Texture2D|Framebuffer|RenderCommand|Shader|Camera2DComponent|Camera2DSystem|PointLight2DComponent|LightRenderer2D|PostProcessor|ParticleSystem|ParticleEmitterComponent|Tilemap|Tileset|CompositeSprite|TextureAtlas)\b",
                        line,
                    ):
                        errors.append(
                            f"[STALE_NAMESPACE] {rel}:{line_no} -> pre-0.2.0 namespace"
                        )

    return errors


def check_header_symbols() -> List[str]:
    errors: List[str] = []
    for rel_header, symbols in HEADER_SYMBOL_CHECKS.items():
        header_path = REPO_ROOT / rel_header
        if not header_path.exists():
            errors.append(f"[MISSING_HEADER] {rel_header}")
            continue
        content = header_path.read_text(encoding="utf-8")
        for sym in symbols:
            if not re.search(rf"\b{re.escape(sym)}\b", content):
                errors.append(f"[MISSING_SYMBOL] {rel_header} missing '{sym}'")
    return errors


def check_header_doc_coverage() -> List[str]:
    errors: List[str] = []
    include_engine = REPO_ROOT / "include" / "engine"
    if not include_engine.exists():
        return errors

    doc_corpus_parts: List[str] = []
    for sub in ("docs/subsystems", "docs/guides"):
        sub_dir = REPO_ROOT / sub
        if not sub_dir.exists():
            continue
        for md in sorted(sub_dir.rglob("*.md")):
            doc_corpus_parts.append(md.read_text(encoding="utf-8", errors="replace"))
    corpus = "\n".join(doc_corpus_parts)

    seen_headers: Set[str] = set()
    for header in sorted(include_engine.rglob("*.h")):
        rel = header.relative_to(include_engine)
        if len(rel.parts) == 1:
            continue
        text = header.read_text(encoding="utf-8", errors="replace")
        if "@deprecated-forwarding-header" in text:
            continue
        name = header.name
        if name in seen_headers:
            continue
        seen_headers.add(name)
        if name not in corpus:
            errors.append(
                f"[UNDOCUMENTED_HEADER] include/engine/{rel.as_posix()} not referenced in docs/subsystems/ or docs/guides/"
            )
    return errors


def check_changelog_on_header_diff() -> List[str]:
    changelog = REPO_ROOT / "CHANGELOG.md"
    if not changelog.exists():
        return []
    try:
        res = subprocess.run(
            ["git", "diff", "--name-only", "origin/main...HEAD"],
            cwd=REPO_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )
        res_wt = subprocess.run(
            ["git", "diff", "--name-only", "HEAD"],
            cwd=REPO_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )
        res_untracked = subprocess.run(
            ["git", "ls-files", "--others", "--exclude-standard"],
            cwd=REPO_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )
    except OSError:
        return []
    changed = set((res.stdout + "\n" + res_wt.stdout + "\n" + res_untracked.stdout).splitlines())
    touched_headers = [p for p in changed if p.startswith("include/engine/")]
    if touched_headers and "CHANGELOG.md" not in changed:
        return [
            "[MISSING_CHANGELOG] include/engine/ modified without updating CHANGELOG.md"
        ]
    return []


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--strict",
        action="store_true",
        default=True,
        help="Strict checks are enabled by default (kept for backward compatibility).",
    )
    parser.add_argument(
        "--no-strict",
        dest="strict",
        action="store_false",
        help="Disable strict checks (make editor ban, 100%% header doc coverage, CHANGELOG diff check).",
    )
    args = parser.parse_args()

    md_files = collect_markdown_files()
    errors: List[str] = []
    errors.extend(check_links_and_staleness(md_files, strict=args.strict))
    errors.extend(check_header_symbols())
    if args.strict:
        errors.extend(check_header_doc_coverage())
        errors.extend(check_changelog_on_header_diff())

    if errors:
        for err in errors:
            sys.stderr.write(err + "\n")
        sys.stderr.write(f"docs-check FAILED ({len(errors)} issue(s)).\n")
        return 1

    mode = "PASS (strict)" if args.strict else "PASS"
    print(
        f"docs-check {mode} ({len(md_files)} markdown files checked, "
        f"{len(HEADER_SYMBOL_CHECKS)} headers verified)."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
