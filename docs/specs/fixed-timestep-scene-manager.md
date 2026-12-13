---
feature: fixed-timestep-scene-manager
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/core/application.h
  - include/engine/core/clock.h
  - include/engine/core/scene.h
  - include/engine/core/timestep.h
  - src/engine/core/application.cpp
  - src/engine/core/clock.cpp
  - src/engine/core/scene_manager.cpp
  - tests/scene_tween_test.cpp
---

# Feature Spec: `fixed-timestep-scene-manager`

## Goal & Acceptance Criteria

* **Summary**:
  * Add deterministic fixed-timestep simulation accumulation (`FixedTimestepAccumulator`, `AppConfig::fixed_dt`/`max_frame_dt`/`max_fixed_steps_per_frame`, `Application::OnFixedUpdate`), monotonic `Clock` delta sanitization, and optional `SceneManager` lifecycle integration (`EnableSceneManager`, `AttachSceneManager`, `Scene::OnFixedUpdate`, `SceneManager::Shutdown`) in `Application`.
* **Functional Requirements**:
  * [x] Preserve `Application::OnUpdate(float dt)`, `Application::OnRender(float width, float height)`, and `--frames N` headless behavior.
  * [x] Clamp raw frame deltas (`0`, negative, NaN/Inf -> `0`; hitches -> `max_frame_dt`), step `OnFixedUpdate(fixed_dt)` deterministically up to `max_fixed_steps_per_frame`, and discard stale excess debt on cap.
  * [x] Support optional owned (`EnableSceneManager()`) or external (`AttachSceneManager(...)`) `SceneManager` on `Application`, invoking `FixedUpdate`, `Update`, `Render`, and GL-safe pre-window teardown `Shutdown()`.
* **Acceptance Criteria**:
  * [x] Unit tests in `tests/scene_tween_test.cpp` verify accumulator edge cases and `SceneManager` fixed/shutdown hooks.
  * [x] `make format`, `make build`, `make test`, headless demo `--frames 5` runs, and `./scripts/check_spec_gate.sh` pass cleanly.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/core/clock.h` — `std::chrono::steady_clock` monotonic time points and sanitized non-negative delta calculation.
  * `include/engine/core/timestep.h` — `FixedTimestepAccumulator`.
  * `include/engine/core/scene.h` — `Scene::OnFixedUpdate`, `SceneManager::FixedUpdate`, `SceneManager::Shutdown`, `SceneManager::HasScene`.
  * `include/engine/core/application.h` — `AppConfig` fixed-step/scene options, `Application::OnFixedUpdate`, `EnableSceneManager`, `AttachSceneManager`, `GetSceneManager`, `GetFixedInterpolationAlpha`.

---

## Implementation & Verification Log

* **Files Modified**:
  * `include/engine/core/clock.h`, `src/engine/core/clock.cpp`
  * `include/engine/core/timestep.h`
  * `include/engine/core/scene.h`, `src/engine/core/scene_manager.cpp`
  * `include/engine/core/application.h`, `src/engine/core/application.cpp`
  * `tests/scene_tween_test.cpp`
* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: pass (exit 0).
  * `make build`: clean build (`-Wall -Wextra -Wpedantic`).
  * `make test`: `124/124` tests passing.
  * Headless `--frames 5` (`tut_01_hello_app`, `tut_04_tilemap_and_lighting`, `tech_sprites_tilemaps`): exit 0.

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: None.
