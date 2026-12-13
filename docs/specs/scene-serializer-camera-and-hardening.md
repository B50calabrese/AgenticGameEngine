---
feature: scene-serializer-camera-and-hardening
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/serialization/save_state.h
  - src/engine/serialization/save_state.cpp
  - src/engine/serialization/scene_serializer.cpp
  - demos/tech/sprites_tilemaps/main.cpp
  - tests/audio_serialization_test.cpp
---

# Feature Spec: `scene-serializer-camera-and-hardening`

## Goal & Acceptance Criteria

* **Summary**:
  * Complete `SceneSerializer` round-trip support for `Camera2DComponent` (including entity target remapping), preserve deterministic hierarchy sibling ordering across `Save` -> `Load`, defer `TilemapSystem::SyncAllDirtyColliders` to callers after load (`colliders_dirty = true`), add `SaveState::SetUint32`/`GetUint32` + string newline sanitization, and harden `Load()` against malformed/negative/cyclic inputs.
* **Functional Requirements**:
  * [x] Preserve `SceneSerializer::Save` and `SceneSerializer::Load` signatures and legacy `.scene` backward compatibility.
  * [x] Remap `Camera2DComponent::target` via entity save indices (resolving invalid/unreferenced IDs safely to `kNullEntity`).
  * [x] Preserve child sibling order via root-to-child `Hierarchy::VisitSubtree` serialization on `Save`.
  * [x] Mark loaded `TilemapComponent`s `colliders_dirty = true` without spawning duplicate colliders until `TilemapSystem::SyncAllDirtyColliders()` is called.
  * [x] Guard negative/oversized counts, cyclic hierarchy links, and multi-line strings safely.
* **Acceptance Criteria**:
  * [x] Unit tests in `tests/audio_serialization_test.cpp` verify Camera2D remapping, sibling order, deferred collider sync, and malformed `.scene` resilience.
  * [x] `make format`, `make build`, `make test`, and `./scripts/check_spec_gate.sh` pass cleanly.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/serialization/save_state.h` — `SaveState::SetUint32`, `SaveState::GetUint32`.
  * `include/engine/serialization/scene_serializer.h` — public API unchanged.

---

## Implementation & Verification Log

* **Files Modified**:
  * `include/engine/serialization/save_state.h`, `src/engine/serialization/save_state.cpp`
  * `src/engine/serialization/scene_serializer.cpp`
  * `demos/tech/sprites_tilemaps/main.cpp`
  * `tests/audio_serialization_test.cpp`
* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: pass (exit 0).
  * `make build` & `make test`: `126/126` tests passing (`100% tests passed, 0 tests failed`).
  * `./build/tests/audio_serialization_test`: 8/8 tests passing.

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: None.
