# ADR 0009: Embedded Lua 5.4 Scripting, Opaque VM Isolation & Per-Entity `_ENV` Sandboxes

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems Agent
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

Gameplay iteration in **AgenticGameEngine** requires a fast, hot-reloadable scripting layer integrated with ECS components, input actions, audio, 2D physics queries, and events. At the same time:
1. Submodule consumers linking `engine::engine` must not have C Lua headers (`lua.h`, `lauxlib.h`) leaked into their include path.
2. Multiple entities running different `.lua` scripts inside a single shared `lua_State` must not overwrite each other's `on_create()` / `on_update()` functions or entity-local state variables.
3. Lua event callbacks must never dangle when an entity, `Registry`, or `LuaState` is destroyed.

## Considered Options

* **Option 1: Header-Only C++ Binding Template Library (e.g., `sol2`) in Public Headers**
  * *Pros*: Ergonomic automatic C++ type reflection.
  * *Cons*: Requires `#include <lua.h>` and heavy template headers in public headers, increases compile times, and leaks third-party types across the submodule boundary.
* **Option 2: Separate `lua_State*` VM Instance Per Scripted Entity**
  * *Pros*: Complete memory isolation between entities.
  * *Cons*: High per-entity memory footprint, slow entity spawning, and awkward cross-entity event communication.
* **Option 3: Opaque RAII `LuaState` Wrapper + Shared Lua 5.4 VM with Per-Entity `_ENV` Tables + Procedural `engine.*` C Bindings**
  * *Pros*: Zero Lua header leakage (`struct lua_State;` forward declaration in `include/engine/scripting/lua_state.h`); lightweight per-entity sandboxing inside one VM; deterministic RAII listener cleanup and timestamp-based file hot-reload.
  * *Cons*: New engine bindings are registered explicitly via C functions in `src/engine/scripting/lua_state.cpp` rather than auto-generated templates.

## Decision Outcome

Chosen option: **Option 3 — Private Lua 5.4 Static Target, Opaque Move-Only `LuaState`, Per-Entity `_ENV` Sandboxes, and `ScriptSystem` Hot-Reload**.

### Key Architectural Invariants

1. **Build & Header Encapsulation (`CMakeLists.txt`, `include/engine/scripting/lua_state.h`)**:
   * Lua 5.4.6 is compiled into a private static library (`target_link_libraries(engine PRIVATE lua_static)`).
   * `lua_state.h` forward-declares `struct lua_State;` and exposes a move-only RAII `LuaState` class (`LuaState(const LuaState&) = delete`), keeping `include/engine/` completely free of Lua C headers.
2. **Per-Entity `_ENV` Isolation (`LuaState::LoadEntityScript*`, `CallEntityFunction`)**:
   * Each scripted entity receives an isolated environment table stored in the Lua registry with metatable `{ __index = _G }` attached as upvalue 1 (`_ENV`) of the compiled chunk.
   * Scripts can read standard libraries and the global `engine.*` table via `__index`, while functions (`on_create`, `on_update`) and entity variables (`entity_id`, `dt`, custom fields) stay private to that entity.
   * `CallEntityFunction` uses raw table lookup (`lua_rawget`) on the entity's `_ENV` so a missing hook on one entity never accidentally invokes a global function from another script.
3. **Safe ECS & Event Bridging (`BindRegistry`, `EventBridge`)**:
   * `RegisterEngineBindings()` populates the procedural `engine.*` Lua table (logging, primitive drawing, key/action polling, ECS transform/velocity/AABB overlap/animation helpers, hierarchy queries, audio, save-state integers, global `EventBus` `emit`/`on`, and hierarchical `EntityEvents` `on_self`/`on_entity`/`emit_to`/`emit_up`/`emit_down`).
   * `BindRegistry(Registry*)` tracks `Registry::LifetimeHandle()` (`std::shared_ptr<Registry*>`) and registers an `OnEntityDestroyed` callback so destroying an entity automatically frees its `_ENV` reference (`DestroyEntityEnv`) and Lua entity listeners; `~LuaState()` and `ClearEventListeners()` unsubscribe all global `EventBus` and `EntityEvents` callbacks.
   * `engine.destroy_entity` routes through `Registry::QueueDestroy` so scripts never invalidate active `ScriptSystem` iteration.
4. **Live File Hot-Reload (`include/engine/scripting/script_system.h`, `src/engine/scripting/script_system.cpp`)**:
   * `ScriptSystem::Update` inspects `std::filesystem::last_write_time(script.script_path)` on every `ScriptComponent`. When uninitialized or modified on disk, it reloads the script into the entity's isolated `_ENV`, injects `entity_id` and `dt`, and invokes `on_create()` before running per-frame `on_update()`.

### Consequences

* **Positive**:
  * Clean submodule public API with zero third-party scripting header exposure and fast C++ incremental builds.
  * Hundreds of entities share a single Lua 5.4 VM without global namespace collisions, supporting live `.lua` hot-reload in demos and the editor.
  * RAII `EventBridge` + `LifetimeHandle` eliminates dangling C++/Lua callbacks across scene reloads and entity destruction.
* **Negative**:
  * Binding new C++ subsystems to Lua requires explicit stack-marshaling functions in `src/engine/scripting/lua_state.cpp`.
  * `LuaState` and `ScriptSystem::Update` are single-threaded and must execute on the main simulation thread.
* **Compliance**:
  * Verified by `tests/lua_test.cpp`, `tests/m11_test.cpp` (`LuaEnvIsolationTest`, `LuaEventBusTest`), and `tests/hierarchy_test.cpp` (`LuaHierarchyEventTest`).
