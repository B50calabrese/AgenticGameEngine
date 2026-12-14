---
feature: tier1-1a-drop-editor-debug-draw
status: APPROVED
owner: orchestrator
allowed_paths:
  - CMakeLists.txt
  - Makefile
  - tools/
  - include/engine/engine.h
  - include/engine/debug/
  - src/engine/debug/
  - tests/debug_test.cpp
  - tests/editor_viewport_asset_test.cpp
---

# Feature Spec: `tier1-1a-drop-editor-debug-draw`

## Goal & Acceptance Criteria

* **Summary**:
  * Remove the Dear ImGui editor (`tools/editor`, `imgui_docking`, `tests/editor_viewport_asset_test.cpp`, `Makefile` `editor` target) while keeping `engine::engine`, `age_runtime`, `age_cli`, and `demos/editor_samples/` intact, and add `engine::debug::DebugDraw2D` for toggleable world-space collider, tilemap, camera, and ray debug visualization.
* **Functional Requirements**:
  * [x] Zero Dear ImGui or `tools/editor` references remain in `CMakeLists.txt`, `tools/CMakeLists.txt`, or `Makefile`.
  * [x] `DebugDraw2D` (`include/engine/debug/debug_draw_2d.h`) queues standalone (`DrawLine`, `DrawBox`, `DrawCircle`, `DrawRayHit`) and optional ECS/Camera helpers (`DrawColliders`, `DrawTilemapColliders`, `DrawCameraBounds`) built on `PrimitiveRenderer` without per-frame heap allocations.
* **Non-Functional Constraints & Edge Cases**:
  * Zero vendor leakage or `using namespace` in `include/engine/`.
  * Disabled `DebugDraw2D` turns `Draw*` calls into no-ops cleanly.
* **Acceptance Criteria**:
  * [x] `make format`, `make build`, `make test`, and `make age-tool-test` pass.
  * [x] `./build/demos/tut_02_ecs_physics_camera --frames 5` passes.
  * [x] `./scripts/check_spec_gate.sh` passes.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/debug/debug_draw_2d.h` (`engine::debug::DebugDraw2D`), exported via `include/engine/engine.h`.
* **Build / ADR Impact**:
  * Removed `imgui` FetchContent / `imgui_docking` and `editor` executable; added `src/engine/debug/debug_draw_2d.cpp` to `engine`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: `PASS`
  * `make build`: `PASS` (including `age_runtime`, zero ImGui targets)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 127`)
  * `make age-tool-test`: `PASS` (`Ran 6 tests`, `OK`)
  * `./build/demos/tut_02_ecs_physics_camera --frames 5`: `PASS` (exit 0)
  * `./scripts/check_spec_gate.sh`: `PASS`

---

## Review Findings

* Approved.
