---
feature: spritesheet-multilayer-tilemap-serialization
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/core/asset_manager.h
  - include/engine/ecs/components.h
  - include/engine/renderer/primitive_renderer.h
  - include/engine/renderer/render_queue.h
  - include/engine/renderer/sprite_animation.h
  - include/engine/renderer/texture.h
  - include/engine/renderer/tilemap.h
  - include/engine/renderer/tileset.h
  - src/engine/core/asset_manager.cpp
  - src/engine/ecs/animation_system.cpp
  - src/engine/ecs/tilemap_component.cpp
  - src/engine/renderer/opengl_texture.h
  - src/engine/renderer/opengl_texture.cpp
  - src/engine/renderer/primitive_renderer.cpp
  - src/engine/renderer/render_queue.cpp
  - src/engine/renderer/tilemap.cpp
  - src/engine/renderer/tileset.cpp
  - src/engine/renderer/tileset_loader.cpp
  - src/engine/serialization/scene_serializer.cpp
  - tests/CMakeLists.txt
  - tests/audio_serialization_test.cpp
  - tests/renderer_test.cpp
  - tests/sprite_sheet_test.cpp
  - tests/texture_test.cpp
  - tests/tilemap_ecs_test.cpp
  - tests/tileset_test.cpp
  - demos/tech/sprites_tilemaps/
  - demos/CMakeLists.txt
  - demos/README.md
  - Makefile
  - docs/subsystems/renderer.md
  - docs/subsystems/ecs.md
  - docs/subsystems/audio_serialization.md
  - docs/guides/lua_scripting_reference.md
  - TASKS.md
---

# Feature Spec: `spritesheet-multilayer-tilemap-serialization`

## Goal & Acceptance Criteria

* **Summary**:
  * Upgrade sprite sheet rendering/animation (`TextureFilter`/`TextureWrap`, `SpriteDrawParams` with `flip_x`/`flip_y`/`pivot`/`anchor_at_pivot`, non-uniform `SpriteFrame` clips with per-frame durations & `"anim_frame"` `AnimationSystem` events), multi-layer & flagged tilemaps (`TileFlagBits`, ordered `TileLayer`, flag/shape-aware greedy collider baking, ECS `TilemapSystem` trigger/layer/mask sync), full `SceneSerializer` round-trip (`TilemapComponent`, multi-clip `SpriteComponent`, `BoxCollider2DComponent` layers, `HierarchyComponent` parent links), and a dedicated `tech_sprites_tilemaps` showcase demo.
* **Functional Requirements**:
  * [x] Pixel-art `TextureFilter::kNearest` / `TextureWrap::kClampToEdge` support on `Texture2D::Create` and `AssetManager::GetTexture` without colliding with default linear cache entries.
  * [x] `SpriteDrawParams` (`flip_x`, `flip_y`, `pivot`, `anchor_at_pivot`) in `PrimitiveRenderer` and `RenderQueue`, preserving all existing overloads.
  * [x] Non-uniform `SpriteFrame` sub-rects, per-frame durations, flipping, and `"anim_frame"` event delivery in `SpriteAnimation` and `AnimationSystem`.
  * [x] `TileFlagBits`, ordered multi-layer `TileLayer` grids, and flag/shape-aware greedy collider baking in `Tileset` / `TilesetLoader` / `Tilemap` / `TilemapSystem`.
  * [x] Full `SceneSerializer::Save` / `Load` round-trip for `TilemapComponent`, multi-clip `SpriteComponent`, `BoxCollider2DComponent`, and `HierarchyComponent`, excluding auto-baked colliders on save and regenerating them on load.
  * [x] Interactive `tech_sprites_tilemaps` tech demo in `demos/tech/sprites_tilemaps/`.
* **Acceptance Criteria**:
  * [x] Public headers in `include/engine/` remain free of GLFW/OpenGL/GLAD/ImGui/Lua/`src/` includes and `using namespace` directives.
  * [x] Unit tests across `texture_test`, `renderer_test`, `sprite_sheet_test`, `tileset_test`, `tilemap_ecs_test`, and `audio_serialization_test` pass 100% via `make test`.
  * [x] `make format`, `make build`, `make test`, and `./scripts/check_spec_gate.sh` pass cleanly.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/renderer/texture.h`, `include/engine/core/asset_manager.h` — `TextureFilter`, `TextureWrap`, `TextureSpecification` sampling options, and `AssetManager::GetTexture(path, options)`.
  * `include/engine/renderer/primitive_renderer.h`, `include/engine/renderer/render_queue.h` — `SpriteDrawParams` (`uv_min`, `uv_max`, `pivot`, `rotation_radians`, `tint`, `flip_x`, `flip_y`, `anchor_at_pivot`) and overloads.
  * `include/engine/renderer/sprite_animation.h`, `include/engine/ecs/components.h` — `SpriteFrame`, per-frame durations/events, axis flip flags, `SpriteComponent::flip_x`/`flip_y`/`pivot`.
  * `include/engine/renderer/tileset.h`, `include/engine/renderer/tilemap.h` — `TileFlagBits`, `TileLayer`, extended `TileColliderRect`, multi-layer rendering & flag/shape-aware greedy collider baking.
  * `include/engine/ecs/tilemap_component.h`, `include/engine/serialization/scene_serializer.h` — `TilemapSystem` trigger/layer sync and `SceneSerializer` hierarchy/tilemap/multi-clip sprite round-trip.

---

## Implementation & Verification Log

* **Files Modified / Created**:
  * Phase 1–5 engine headers, implementations, and unit tests (`texture_test`, `renderer_test`, `sprite_sheet_test`, `tileset_test`, `tilemap_ecs_test`, `audio_serialization_test`).
  * `demos/tech/sprites_tilemaps/main.cpp`, `demos/tech/sprites_tilemaps/tech_tileset.lua`, `demos/CMakeLists.txt`, `demos/README.md`, `Makefile`.
  * `docs/subsystems/renderer.md`, `docs/subsystems/ecs.md`, `docs/subsystems/audio_serialization.md`, `docs/guides/lua_scripting_reference.md`, `TASKS.md`.
* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: pass (exit 0).
  * `make build`: clean build including `tech_sprites_tilemaps`.
  * `make test`: `120/120` tests passing.
  * `./build/demos/tech_sprites_tilemaps --frames 5`: pass (exit 0).
  * `./scripts/check_spec_gate.sh`: `PASS`.

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: None.
* **Audit Summary**: Zero vendor header leakage or `using namespace` in `include/engine/`; zero per-frame heap allocations in `PrimitiveRenderer` / `RenderTilemap`; all backward-compatibility overloads and legacy `.scene` defaults preserved; all tests, formatting, docs links, and spec gate checks pass.
