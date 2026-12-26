---
feature: v02x-runtime-and-doc-hardening
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/renderer/effects/post_processor.h
  - include/engine/ui/ui_context.h
  - include/engine/scripting/lua_state.h
  - src/engine/scripting/
  - src/engine/ecs/
  - src/engine/renderer/post_processor.cpp
  - src/engine/ui/ui_context.cpp
  - demos/games/emberkeep/scenes/
  - demos/games/action_adventure/renderer.cpp
  - demos/tech/ui_camera_physics/main.cpp
  - demos/tech/composite_sprites/main.cpp
  - tests/lua_test.cpp
  - tests/ui_test.cpp
  - tests/lighting_postprocess_test.cpp
  - docs/
  - CHANGELOG.md
---

# Feature Spec: `v02x-runtime-and-doc-hardening`

## Goal & Acceptance Criteria

* **Summary**:
  * Harden six v0.2.x runtime, memory-allocation, viewport, UI, scripting-isolation, and documentation gaps while keeping engine version at `0.2.0` and retaining all existing `@deprecated-forwarding-header` shims.
* **Functional Requirements**:
  * [x] **Fix 1 — Lua Hot-Reload Listener & Timer Cleanup**: Clear `entity_listeners` (`engine.on_self`) and entity-owned timers (`engine.after` / `engine.every`) in `LuaState::CreateOrResetEntityEnv()` before re-executing the script and `on_create()`. Unsubscribe removed listeners from `Registry::Events()` when active.
  * [x] **Fix 2 — ECS Hot-Loop Zero-Allocation Scratch Buffers**: Reuse static scratch vectors in `TransformHierarchySystem::Update()` and `AnimationSystem::Update()`, and iterate intrusive `HierarchyComponent` sibling links (`last_child` / `prev_sibling`) directly instead of calling `Hierarchy::GetChildren()`.
  * [x] **Fix 3 — PostProcessor Virtual-Resolution Viewport**: Add `PostProcessor::EndSceneAndPresent(target_x, target_y, target_width, target_height)` to preserve `ScaleMode` letterboxing outside the target viewport; keep the 2-arg overload forwarding to `(0, 0, target_width, target_height)`.
  * [x] **Fix 4 — UIContext Virtual Mouse Safety**: Add `UIContext::BeginFrame(const engine::math::Vector2& mouse_pos)` polling `MouseButton::Left` automatically; mark `BeginFrame(float viewport_height)` `[[deprecated]]` and migrate internal demos/tests.
  * [x] **Fix 5 — Lua SaveState Isolation & Binding**: Remove the function-local static `SaveState` in `lua_bindings_world.cpp`; add per-`LuaState` owned default `SaveState` + `BindSaveState(SaveState*)` + `GetSaveState()` + `GetBridgeSaveState(lua_State*)`.
  * [x] **Fix 6 — Doc & `render25d` Sync**: Update legacy `0.1.0` paths in `docs/subsystems/core.md`, `docs/subsystems/audio_serialization.md`, `docs/guides/end_to_end_systems_guide.md`, and `docs/guides/visuals_audio_physics_guide.md`; document `engine::renderer::render25d` in `docs/architecture/overview.md` and `docs/subsystems/renderer.md`; update `CHANGELOG.md` under `[Unreleased]`.
* **Non-Functional Constraints & Edge Cases**:
  * Keep engine version at `0.2.0` and retain all `@deprecated-forwarding-header` shims.
  * Maintain strict 4-layer acyclic DAG and zero vendor header leakage in `include/engine/`.
  * All demos continue supporting `--frames N` headless smoke runs.
* **Acceptance Criteria**:
  * [x] Public headers remain free of GLFW/OpenGL/ImGui/Lua leakage.
  * [x] Google Tests added/updated in `tests/lua_test.cpp`, `tests/ui_test.cpp`, and `tests/lighting_postprocess_test.cpp` and passing via `make test`.
  * [x] `make format`, `make build`, `make test`, `make check`, and `--frames 5` smoke tests pass with zero edits outside `allowed_paths`.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/renderer/effects/post_processor.h`
  * `include/engine/ui/ui_context.h`
  * `include/engine/scripting/lua_state.h`
* **Key Types, Signatures & Ownership (RAII)**:
  ```cpp
  namespace engine::renderer::effects {
  class PostProcessor {
   public:
    void EndSceneAndPresent(std::uint32_t target_width, std::uint32_t target_height);
    void EndSceneAndPresent(std::uint32_t target_x, std::uint32_t target_y,
                            std::uint32_t target_width, std::uint32_t target_height);
  };
  }  // namespace engine::renderer::effects

  namespace engine::ui {
  class UIContext {
   public:
    [[deprecated("Use BeginFrame(const engine::math::Vector2& mouse_pos) with "
                 "Application::GetVirtualMousePosition() or Input::GetMousePositionBottomLeft().")]]
    void BeginFrame(float viewport_height);
    void BeginFrame(const engine::math::Vector2& mouse_pos);
    void BeginFrame(const engine::math::Vector2& mouse_pos, bool mouse_down);
  };
  }  // namespace engine::ui

  namespace engine::serialization {
  class SaveState;
  }  // namespace engine::serialization

  namespace engine::scripting {
  class LuaState {
   public:
    void BindSaveState(engine::serialization::SaveState* save_state);
    engine::serialization::SaveState& GetSaveState();
    const engine::serialization::SaveState& GetSaveState() const;
    static engine::serialization::SaveState* GetBridgeSaveState(lua_State* L);
  };
  }  // namespace engine::scripting
  ```
* **Build / ADR Impact**:
  * CMake / Makefile changes: None
  * ADR: None required (hardening within existing ADR 0019 architecture)

---

## Changelog & Migration Impact

* **Version**: `0.2.0` (unchanged)
* **Changelog Entry**: `CHANGELOG.md` `[Unreleased]` documenting Fixes 1–6 and the `[[deprecated]]` note for `UIContext::BeginFrame(float viewport_height)` -> `UIContext::BeginFrame(const engine::math::Vector2& mouse_pos)`.
* **Migration Guide**: None required (non-breaking `0.2.x` deprecation; old overload remains functional).

---

## Implementation & Verification Log

* **Files Modified**:
  * `include/engine/renderer/effects/post_processor.h`, `src/engine/renderer/post_processor.cpp` — Added `EndSceneAndPresent(target_x, target_y, target_width, target_height)` with scissor-scoped viewport clear preserving `ScaleMode` letterboxing; 2-arg overload forwards to `(0, 0, w, h)`.
  * `include/engine/ui/ui_context.h`, `src/engine/ui/ui_context.cpp` — Added `BeginFrame(const Vector2& mouse_pos)` polling `MouseButton::Left`; marked `BeginFrame(float viewport_height)` `[[deprecated]]`.
  * `include/engine/scripting/lua_state.h`, `src/engine/scripting/lua_state_internal.h`, `src/engine/scripting/lua_state.cpp`, `src/engine/scripting/lua_bindings_world.cpp` — Added `ClearEntityListenersAndTimers()` invoked on `CreateOrResetEntityEnv()` hot-reload (unsubscribing from `Registry::Events()`); replaced function-local static `SaveState` with per-`LuaState` owned default + `BindSaveState` / `GetSaveState` / `GetBridgeSaveState`.
  * `src/engine/ecs/hierarchy.cpp`, `src/engine/ecs/animation_system.cpp` — Reused static scratch buffers and replaced `Hierarchy::GetChildren()` with direct reverse intrusive `last_child` / `prev_sibling` traversal.
  * `demos/games/emberkeep/scenes/{title,result,dungeon}_scene.cpp`, `demos/games/action_adventure/renderer.cpp`, `demos/tech/ui_camera_physics/main.cpp`, `demos/tech/composite_sprites/main.cpp` — Migrated away from deprecated `UIContext::BeginFrame(float)`.
  * `tests/lua_test.cpp`, `tests/ui_test.cpp`, `tests/lighting_postprocess_test.cpp` — Added Google Tests for hot-reload cleanup, `SaveState` isolation/binding, `UIContext::BeginFrame(Vector2)`, and `PostProcessor` viewport overload.
  * `docs/subsystems/{core,audio_serialization,renderer,ui,scripting}.md`, `docs/guides/{end_to_end_systems_guide,visuals_audio_physics_guide}.md`, `docs/architecture/overview.md`, `CHANGELOG.md` — Synced legacy `0.1.0` paths, documented `render25d`, and updated `[Unreleased]`.
* **Verification Outputs**:
  * `make format`: PASS
  * `make build`: PASS (zero compiler / deprecation warnings)
  * `make test`: PASS (180/180 tests)
  * `make check`: PASS (run in Slice 4 final gate)
  * `--frames 5` smoke tests: PASS (run in Slice 4 final gate)

---

## Review Findings

* No Blockers or Majors; all 6 fixes verified within `allowed_paths` with zero warnings.
* **Note**: Emberkeep scenes migrated to `Input::GetMousePositionBottomLeft(h)` because `Application::GetVirtualMousePosition()` is `protected` and Emberkeep uses `ScaleMode::kNone`.
