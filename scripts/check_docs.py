#!/usr/bin/env python3
"""Validate internal Markdown links, stale API tokens, and documented public symbols."""

from pathlib import Path
import re
import sys
from typing import Dict, List, Tuple

REPO_ROOT = Path(__file__).resolve().parents[1]

RE_MD_LINK = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")
RE_INLINE_CODE = re.compile(r"`[^`]*`")
RE_FENCE = re.compile(r"^\s*```")

HEADER_SYMBOL_CHECKS: Dict[str, List[str]] = {
    "include/engine/core/application.h": [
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
    "include/engine/core/asset_manager.h": [
        "SetAssetRoot",
        "ResolvePath",
        "GetTexture",
        "GetFont",
    ],
    "include/engine/input/input.h": [
        "GetMousePosition",
        "GetMousePositionBottomLeft",
        "BindAction",
        "BindActionGamepad",
        "IsGamepadConnected",
        "GetGamepadAxis",
        "SetSimulatedKeyState",
    ],
    "include/engine/renderer/material.h": [
        "MaterialPreset",
        "HitFlash",
        "Material2D",
        "CreatePreset",
        "CreateFromFragmentFile",
        "ReloadIfModified",
    ],
    "include/engine/renderer/particle_system.h": [
        "ParticleEmitterConfig",
        "ParticleEmitterComponent",
        "EmitBurst",
        "ParticleSystem",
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
    "include/engine/renderer/texture.h": [
        "TextureSpecification",
        "TextureFilter",
        "kNearest",
        "kClampToEdge",
    ],
    "include/engine/renderer/sprite_animation.h": [
        "SpriteFrame",
        "SpriteAnimation",
    ],
    "include/engine/renderer/composite_sprite.h": [
        "CompositeSprite",
        "LayerSlot",
        "SlotBindingMode",
    ],
    "include/engine/renderer/socket_rig.h": [
        "SocketRig",
        "RigRegistry",
        "LoadSocketsFile",
    ],
    "include/engine/renderer/visual_catalog.h": [
        "VisualCatalog",
        "EquipVisual",
        "EquipVisualByName",
    ],
    "include/engine/renderer/composite_sprite_renderer.h": [
        "CompositeQuad",
        "AdvanceCompositeAnimation",
        "BuildCompositeDrawList",
        "SubmitCompositeSprite",
    ],
    "include/engine/ecs/composite_sprite_component.h": [
        "CompositeSpriteComponent",
        "CompositeSpriteSystem",
    ],
    "include/engine/renderer/tilemap.h": [
        "Tilemap",
        "TileLayer",
        "BakeTilemapColliders",
        "RenderTilemap",
    ],
    "include/engine/renderer/tileset.h": [
        "Tileset",
        "TileFlagBits",
        "AutotileRule",
    ],
    "include/engine/renderer/lighting_2d.h": [
        "LightRenderer2D",
        "PointLight2DComponent",
        "RenderLightmap",
        "CompositeMultiply",
    ],
    "include/engine/renderer/post_processor.h": [
        "PostProcessor",
        "PostProcessEffect",
        "BeginScene",
        "EndSceneAndPresent",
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
    "include/engine/serialization/scene_serializer.h": [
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
        if rel.startswith("docs/archive/") or rel == "docs/specs/TEMPLATE.md":
            continue
        files.append(path)
    return [f for f in files if f.exists()]


def check_links_and_staleness(md_files: List[Path]) -> List[str]:
    errors: List[str] = []
    for md_path in md_files:
        rel = md_path.relative_to(REPO_ROOT).as_posix()
        in_history_doc = rel.startswith("docs/specs/") or rel.startswith("docs/adr/")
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


def main() -> int:
    md_files = collect_markdown_files()
    errors: List[str] = []
    errors.extend(check_links_and_staleness(md_files))
    errors.extend(check_header_symbols())

    if errors:
        for err in errors:
            sys.stderr.write(err + "\n")
        sys.stderr.write(f"docs-check FAILED ({len(errors)} issue(s)).\n")
        return 1

    print(
        f"docs-check PASS ({len(md_files)} markdown files checked, "
        f"{len(HEADER_SYMBOL_CHECKS)} headers verified)."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
