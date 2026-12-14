---
feature: tier1-1b-scene-stack-timers-random
status: APPROVED
owner: orchestrator
allowed_paths:
  - CMakeLists.txt
  - include/engine/engine.h
  - include/engine/core/scene.h
  - include/engine/core/timer.h
  - include/engine/core/application.h
  - include/engine/math/random.h
  - include/engine/scripting/lua_state.h
  - src/engine/core/scene_manager.cpp
  - src/engine/core/timer.cpp
  - src/engine/core/application.cpp
  - src/engine/scripting/lua_state.cpp
  - src/engine/scripting/script_system.cpp
  - tests/scene_tween_test.cpp
  - tests/math_test.cpp
  - tests/lua_test.cpp
---

# Feature Spec: `tier1-1b-scene-stack-timers-random`

## Goal & Acceptance Criteria

* **Summary**:
  * Add `SceneManager` overlay stack (`PushScene`, `PopScene`, `OnPause`, `OnResume`, `render_below`, `update_below`), standalone re-entrant `TimerManager` (`After`, `Every`, `Cancel`), `Application` `time_scale` & `paused` stepping, Lua `engine.after`/`engine.every`/`engine.cancel_timer` bindings with RAII cleanup, and deterministic PCG32 `engine::math::Random`.
* **Acceptance Criteria**:
  * [x] Existing `SwitchTo` semantics preserved while `PushScene`/`PopScene` manage stack pause/resume and overlay visibility/updates.
  * [x] Re-entrant timer scheduling/cancellation is safe; Lua timer refs unref cleanly on completion, cancel, `ClearEventListeners()`, and `~LuaState()`.
  * [x] `make format`, `make build`, `make test`, headless demos, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* `include/engine/core/scene.h`, `include/engine/core/timer.h`, `include/engine/core/application.h`, `include/engine/math/random.h`, `include/engine/scripting/lua_state.h`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: `PASS`
  * `make build`: `PASS`
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 131`)
  * `./build/demos/tut_01_hello_app --frames 5`: `PASS`
  * `./build/demos/tut_03_lua_hierarchy_events --frames 5`: `PASS`

---

## Review Findings

* Approved.
