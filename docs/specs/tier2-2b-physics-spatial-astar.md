---
feature: tier2-2b-physics-spatial-astar
status: APPROVED
owner: orchestrator
allowed_paths:
  - CMakeLists.txt
  - include/engine/engine.h
  - include/engine/ecs/components.h
  - include/engine/math/astar_2d.h
  - include/engine/physics/physics_2d.h
  - include/engine/renderer/tilemap.h
  - src/engine/math/astar_2d.cpp
  - src/engine/physics/physics_2d.cpp
  - src/engine/renderer/tilemap.cpp
  - src/engine/serialization/scene_serializer.cpp
  - tests/physics_test.cpp
  - tests/math_test.cpp
  - tests/tilemap_ecs_test.cpp
  - tests/audio_serialization_test.cpp
---

# Feature Spec: `tier2-2b-physics-spatial-astar`

## Goal & Acceptance Criteria

* **Summary**:
  * Add `CircleCollider2DComponent` (with `SceneSerializer` round-trip, Circle-vs-Circle & Circle-vs-AABB resolution, and `Raycast2D`/`OverlapCircle`/`OverlapBox` support), a reusable uniform spatial-hash broadphase in `StepPhysics2D`, standalone `AStarGrid2D` & graph `AStar2D` in `engine::math`, and `BuildAStarGridFromTilemap` in `tilemap.h`.
* **Acceptance Criteria**:
  * [x] Spatial hash deduplicates multi-cell pairs and handles oversized colliders cleanly without missed contacts or heap churn.
  * [x] `AStarGrid2D` enforces `allow_diagonal_corner_cutting` and weights, with zero ECS dependencies.
  * [x] `make format`, `make build`, `make test`, headless demos, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* `include/engine/ecs/components.h`, `include/engine/physics/physics_2d.h`, `include/engine/math/astar_2d.h`, `include/engine/renderer/tilemap.h`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: PASS
  * `make build`: PASS
  * `make test`: `100% tests passed, 0 tests failed out of 142`
  * `./build/demos/tut_02_ecs_physics_camera --frames 5`: PASS (exit 0)
  * `./build/demos/tech_gameplay_sandbox --frames 5`: PASS (exit 0)

---

## Review Findings

* Approved.
