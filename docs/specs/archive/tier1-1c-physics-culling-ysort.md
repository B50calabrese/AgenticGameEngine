---
feature: tier1-1c-physics-culling-ysort
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/ecs/components.h
  - include/engine/ecs/tilemap_component.h
  - include/engine/renderer/camera_2d.h
  - include/engine/renderer/tilemap.h
  - include/engine/renderer/render_queue.h
  - src/engine/ecs/tilemap_component.cpp
  - src/engine/physics/physics_2d.cpp
  - src/engine/serialization/scene_serializer.cpp
  - src/engine/renderer/camera_2d.cpp
  - src/engine/renderer/tilemap.cpp
  - src/engine/renderer/render_queue.cpp
  - tests/physics_test.cpp
  - tests/tilemap_ecs_test.cpp
  - tests/renderer_test.cpp
---

# Feature Spec: `tier1-1c-physics-culling-ysort`

## Goal & Acceptance Criteria

* **Summary**:
  * Add `RigidBody2DComponent::drag` exponential damping and `BoxCollider2DComponent::is_one_way` platform resolution (populated from `TileFlagBits::kOneWay`/`kOneWayTop` in `TilemapSystem::SyncColliders` and serialized in `SceneSerializer`), camera-frustum culling helpers (`Camera2DSystem::GetVisibleBounds`, `ComputeVisibleTileRange`, culled `RenderTilemap` / `TilemapSystem::Render`), and `RenderQueue::{ComputeYSortZ, ComputeParallaxPosition}`.
* **Acceptance Criteria**:
  * [x] `StepPhysics2D` damps velocity cleanly with `drag`, passes upward/sideway through `is_one_way` platforms, and lands safely from above.
  * [x] Frustum culling clamps to visible tile ranges accounting for camera zoom, shake offset, and layer offsets.
  * [x] `make format`, `make build`, `make test`, headless demos, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* `include/engine/ecs/components.h`, `include/engine/ecs/tilemap_component.h`, `include/engine/renderer/camera_2d.h`, `include/engine/renderer/tilemap.h`, `include/engine/renderer/render_queue.h`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: `PASS`
  * `make build`: `PASS`
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 135`)
  * `make age-tool-test`: `PASS` (`Ran 6 tests in 0.502s`)
  * Headless `--frames 5` (`tut_01_hello_app`, `tut_02_ecs_physics_camera`, `tut_03_lua_hierarchy_events`, `tut_04_tilemap_and_lighting`, `tech_sprites_tilemaps`, `game_platformer`): `PASS` (all exit 0)
  * `./scripts/check_spec_gate.sh`: `PASS`

---

## Review Findings

* Approved.
