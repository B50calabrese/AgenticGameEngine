# Scripting Subsystem (Lua)

The **Scripting** subsystem (`engine::scripting`) embeds **Lua 5.4** behind an RAII C++ wrapper (`LuaState`) with zero Lua header leakage into downstream consumers, per-entity isolated `_ENV` sandboxes (`LUA-03`), `EventBus` pub/sub bindings, input action queries, and `ScriptSystem` for ECS-driven script execution with live file hot-reloading.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/scripting/lua_state.h`, `include/engine/scripting/script_system.h`
* **Internal Source**: `src/engine/scripting/lua_state.cpp`, `src/engine/scripting/script_system.cpp`
* **Tests**: `tests/lua_test.cpp`, `tests/m11_test.cpp`, `tests/hierarchy_test.cpp`
* **Guide**: [Lua Scripting Reference](../guides/lua_scripting_reference.md)

---

## 1. Architectural Role & Responsibilities

- **Header Isolation**: Wraps `lua_State*` via forward declaration in `lua_state.h` so downstream game projects never include Lua C headers.
- **Per-Entity `_ENV` Sandboxing (`LUA-03`)**: Each scripted entity runs inside its own Lua environment table (`{ __index = _G }`) attached as upvalue 1 (`_ENV`) of its loaded chunk. Script-defined globals (`on_create`, `on_update`, state variables) are isolated per entity and never collide, while standard libraries and `engine.*` remain accessible.
- **ECS & Engine Bridge**: Exposes rendering, raw/action input, `EventBus` messaging, ECS transform/physics, hierarchy, `EntityEvents`, audio, animation, and save-state hooks through the global Lua `engine` table via per-instance upvalues (`EventBridge`).
- **Hot-Reloading**: `ScriptSystem` tracks filesystem modification timestamps on `ScriptComponent::script_path` and automatically reloads modified Lua scripts into the entity's isolated `_ENV` at runtime.

---

## 2. Public API & Key Classes

### A. `LuaState` (`include/engine/scripting/lua_state.h`)

RAII move-only wrapper around a Lua 5.4 virtual machine (`luaL_newstate` + `luaL_openlibs`).

| Method | Signature | Description |
| :--- | :--- | :--- |
| `ExecuteString` | `bool ExecuteString(const std::string& code, std::string* out_error = nullptr)` | Compiles and executes a Lua source string in the global environment. Returns `false` and populates `out_error` on failure. |
| `ExecuteFile` | `bool ExecuteFile(const std::string& path, std::string* out_error = nullptr)` | Loads and executes a `.lua` file from disk in the global environment. |
| `CallFunction` | `bool CallFunction(const std::string& name, std::string* out_error = nullptr)` | Calls a zero-argument global Lua function by name via `lua_pcall`. |
| `LoadEntityScript` | `bool LoadEntityScript(std::uint32_t entity_id, const std::string& path, std::string* out_error = nullptr)` | Loads and executes a `.lua` file inside a fresh isolated `_ENV` table bound to `entity_id`. |
| `LoadEntityScriptString` | `bool LoadEntityScriptString(std::uint32_t entity_id, const std::string& code, std::string* out_error = nullptr)` | Loads and executes a Lua source string inside a fresh isolated `_ENV` table bound to `entity_id`. |
| `CallEntityFunction` (0-arg) | `bool CallEntityFunction(std::uint32_t entity_id, const std::string& name, std::string* out_error = nullptr)` | Calls a zero-argument function inside `entity_id`'s `_ENV` using raw table lookup (`lua_rawget`) so global functions cannot leak across entities. |
| `CallEntityFunction` (1-arg) | `bool CallEntityFunction(std::uint32_t entity_id, const std::string& name, double arg1, std::string* out_error = nullptr)` | Calls a one-argument function (e.g. `on_update(dt)`) inside `entity_id`'s `_ENV`, pushing `arg1` cleanly as argument 1. |
| `SetEntityNumber` | `void SetEntityNumber(std::uint32_t entity_id, const std::string& name, double value)` | Sets a numeric variable inside `entity_id`'s isolated `_ENV`. |
| `GetEntityNumber` | `double GetEntityNumber(std::uint32_t entity_id, const std::string& name, double default_val = 0.0) const` | Reads a numeric variable from `entity_id`'s isolated `_ENV` (returns `default_val` if absent or non-numeric). |
| `DestroyEntityEnv` | `void DestroyEntityEnv(std::uint32_t entity_id)` | Releases the registry reference for `entity_id`'s isolated `_ENV` table. |
| `SetCurrentEntity` / `ClearCurrentEntity` | `void SetCurrentEntity(std::uint32_t entity_id)` / `void ClearCurrentEntity()` | Sets or clears the active entity context used by `engine.on_self(...)` (automatically managed during `LoadEntityScript*` and `CallEntityFunction`). |
| `ClearEventListeners` | `void ClearEventListeners()` | Unsubscribes all Lua global (`engine.on`) and entity-scoped (`engine.on_self`, `engine.on_entity`) callbacks and releases their Lua registry references. |
| `RegisterEngineBindings` | `void RegisterEngineBindings()` | Populates the global `engine` Lua table with all C++ hooks and `KEY_*` constants. |
| `BindRegistry` | `void BindRegistry(engine::ecs::Registry* registry)` | Binds an active ECS `Registry*` so ECS-aware `engine.*` hooks can inspect and mutate entities/components. Pass `nullptr` to unbind. |
| `GetGlobalNumber` | `double GetGlobalNumber(const std::string& name, double default_val = 0.0) const` | Reads a global Lua number, returning `default_val` if absent or non-numeric. |
| `GetGlobalString` | `std::string GetGlobalString(const std::string& name, const std::string& default_val = "") const` | Reads a global Lua string, returning `default_val` if absent or non-string. |
| `IsValid` | `bool IsValid() const` | Returns `true` if the underlying `lua_State*` is non-null. |

### B. `ScriptSystem` (`include/engine/scripting/script_system.h`)

```cpp
namespace engine::scripting {
class ScriptSystem {
 public:
  static void Update(engine::ecs::Registry& registry, LuaState& lua, float dt);
};
}
```

Iterates all entities with a `ScriptComponent`:
1. Skips entities whose `script_path` is empty or does not exist on disk.
2. Checks `std::filesystem::last_write_time(script.script_path)`. If `!script.initialized` or the timestamp differs from `script.last_write_time`, loads the file into the entity's isolated environment via `lua.LoadEntityScript(entity, script.script_path, &err)`, updates `initialized` and `last_write_time`, injects `entity_id` and `dt` into `_ENV` via `lua.SetEntityNumber(...)`, and invokes `lua.CallEntityFunction(entity, "on_create")` (logging errors via `ENGINE_LOG_ERROR` on load failure).
3. Every frame, sets `entity_id` and `dt` in the entity's `_ENV` via `lua.SetEntityNumber(...)` and invokes `lua.CallEntityFunction(entity, "on_update", static_cast<double>(dt))`.

> **Important (`on_update(dt)`)**: Always declare `function on_update(dt)` with a single `dt` parameter in entity scripts—never include `entity_id` in the parameter list. `ScriptSystem::Update` passes `dt` as the single argument and injects `entity_id` into `_ENV`; declaring an extra parameter would shadow `_ENV.entity_id` with `nil`.

---

## 3. Engine Bindings (`engine.*`)

Calling `lua.RegisterEngineBindings()` creates the global `engine` table with the following functions and constants. Hooks marked **(Registry)** require a non-null registry bound via `lua.BindRegistry(&registry)`.

### Core, Rendering, Input & EventBus
| Lua Hook | Signature | Description |
| :--- | :--- | :--- |
| `engine.log` | `engine.log(msg)` | Logs `[Lua] <msg>` via `ENGINE_LOG_INFO`. |
| `engine.draw_quad` | `engine.draw_quad(x, y, w, h [, r, g, b, a])` | Submits a colored quad to `PrimitiveRenderer::DrawQuad` (RGBA default `1.0`). |
| `engine.draw_circle` | `engine.draw_circle(x, y, radius [, r, g, b, a])` | Submits a colored circle to `PrimitiveRenderer::DrawCircle` (RGBA default `1.0`). |
| `engine.is_key_pressed` | `engine.is_key_pressed(key_code) -> bool` | Polls `engine::input::Input::IsKeyPressed`. |
| `engine.is_action_pressed` | `engine.is_action_pressed(action_name) -> bool` | Polls `engine::input::Input::IsActionPressed` for a logical action bound via `Input::BindAction` / `BindActionGamepad`. |
| `engine.is_action_just_pressed` | `engine.is_action_just_pressed(action_name) -> bool` | Polls `engine::input::Input::IsActionJustPressed` (true only on the up $\rightarrow$ down edge frame). |
| `engine.is_action_just_released` | `engine.is_action_just_released(action_name) -> bool` | Polls `engine::input::Input::IsActionJustReleased` (true only on the down $\rightarrow$ up edge frame). |
| `engine.emit` | `engine.emit(event_name [, payload])` | Emits an event on `engine::core::EventBus::Global()` (`payload` defaults to `""`). |
| `engine.on` | `engine.on(event_name, callback)` | Subscribes `callback(payload)` to `engine::core::EventBus::Global()`. Tracked by `LuaState`'s RAII `EventBridge` and automatically unsubscribed on `ClearEventListeners()` or `~LuaState()`. |

### ECS, Physics & Animation **(Registry)**
| Lua Hook | Signature | Description |
| :--- | :--- | :--- |
| `engine.set_position` | `engine.set_position(entity_id, x, y)` | Sets `Transform2DComponent::position` on `entity_id`. |
| `engine.get_position` | `engine.get_position(entity_id) -> x, y` | Returns `Transform2DComponent::position` (`0, 0` if missing or unbound). |
| `engine.move` | `engine.move(entity_id, dx, dy)` | Translates `Transform2DComponent::position` by `(dx, dy)`. |
| `engine.set_velocity` | `engine.set_velocity(entity_id, vx, vy)` | Sets `RigidBody2DComponent::velocity` on `entity_id`. |
| `engine.get_velocity` | `engine.get_velocity(entity_id) -> vx, vy` | Returns `RigidBody2DComponent::velocity` (`0, 0` if missing or unbound). |
| `engine.find_entity` | `engine.find_entity(tag) -> entity_id \| nil` | Finds an entity whose `TagComponent::tag` equals `tag`. Returns `nil` if not found or if no registry is bound (never `0`). |
| `engine.destroy_entity` | `engine.destroy_entity(entity_id)` | Queues `entity_id` for deferred destruction via `Registry::QueueDestroy`. |
| `engine.is_colliding` | `engine.is_colliding(entity_a, entity_b) -> bool` | Performs an AABB overlap test between two entities possessing both `Transform2DComponent` and `BoxCollider2DComponent` (including triggers). |
| `engine.play_anim` | `engine.play_anim(entity_id, clip_name [, force_restart]) -> bool` | Delegates to `AnimationSystem::PlayClip` (`force_restart` defaults to `false`). Returns `true` if `clip_name` exists on `entity_id` and was activated. |
| `engine.get_anim` | `engine.get_anim(entity_id) -> string` | Returns the active animation clip name via `AnimationSystem::GetCurrentClip` (`""` if none or unbound). |
| `engine.raycast` | `engine.raycast(ox, oy, dx, dy, max_dist [, mask]) -> hit [, entity_id, hx, hy, dist]` | Casts a 2D ray via `Raycast2D` against colliders matching `mask` (defaults to `0xFFFFFFFF`). |
| `engine.overlap_circle` | `engine.overlap_circle(cx, cy, radius [, mask]) -> table` | Returns a 1-indexed Lua array of `EntityId`s intersecting `(cx, cy, radius)` matching `mask`. |

### Hierarchy & Entity Events **(Registry)** (`ECS-04`)
| Lua Hook | Signature | Description |
| :--- | :--- | :--- |
| `engine.set_parent` | `engine.set_parent(child, parent [, keep_world]) -> bool` | Reparents `child` under `parent` via `Hierarchy::SetParent` (`keep_world` defaults to `false`). Returns `false` on invalid/cyclic parenting. |
| `engine.clear_parent` | `engine.clear_parent(child [, keep_world])` | Detaches `child` from its parent via `Hierarchy::ClearParent` (`keep_world` defaults to `false`). |
| `engine.get_parent` | `engine.get_parent(entity_id) -> parent_id \| nil` | Returns the parent `EntityId`, or `nil` if `entity_id` is a root or unbound. |
| `engine.get_children` | `engine.get_children(entity_id) -> table` | Returns a 1-indexed Lua array of direct child `EntityId`s. |
| `engine.get_world_position` | `engine.get_world_position(entity_id) -> x, y` | Computes world-space `(x, y)` via `Hierarchy::ComputeWorldTransform`. |
| `engine.on_self` | `engine.on_self(event_name, callback)` | Subscribes `callback(payload, target_id)` on the currently executing entity's `Registry::Events()` channel. Must be called inside an entity script context. |
| `engine.on_entity` | `engine.on_entity(entity_id, event_name, callback)` | Subscribes `callback(payload, target_id)` on `entity_id`'s `Registry::Events()` channel. |
| `engine.emit_to` | `engine.emit_to(target_id, event_name [, payload]) -> bool` | Delivers directly to `target_id` via `Registry::Events().EmitTo`. Returns `true` if consumed. |
| `engine.emit_up` | `engine.emit_up(target_id, event_name [, payload]) -> bool` | Bubbles up `target_id -> parent -> ... -> root` via `Registry::Events().EmitUp`. Returns `true` if consumed. |
| `engine.emit_down` | `engine.emit_down(root_id, event_name [, payload]) -> bool` | Broadcasts pre-order down `root_id`'s subtree via `Registry::Events().EmitDown`. Returns `true` if at least one handler consumed the event. |

> **Consumption Semantics**: If a Lua callback registered via `engine.on_self` or `engine.on_entity` returns any truthy value (e.g. `return true`), `EntityEvent::consumed` is set to `true`—halting ancestor bubbling in `engine.emit_up` or pruning that entity's descendants in `engine.emit_down`.

### Audio & Save State
| Lua Hook | Signature | Description |
| :--- | :--- | :--- |
| `engine.play_sfx` | `engine.play_sfx(path [, volume])` | Loads `path` via `AudioEngine::LoadSound` and plays it via `AudioEngine::PlaySfx` (`volume` defaults to `1.0`). |
| `engine.play_music` | `engine.play_music(path, loop [, volume])` | Plays background music via `AudioEngine::PlayMusic` (`volume` defaults to `1.0`). |
| `engine.stop_music` | `engine.stop_music()` | Stops currently playing music via `AudioEngine::StopMusic`. |
| `engine.save_int` | `engine.save_int(key, value)` | Stores an integer in the scripting subsystem's shared `SaveState`. |
| `engine.load_int` | `engine.load_int(key [, default_val]) -> int` | Retrieves an integer from the scripting subsystem's shared `SaveState` (`default_val` defaults to `0`). |

### Key Constants (`engine.KEY_*`)
The following integer key codes from `engine::input::KeyCode` are exported on the `engine` table for use with `engine.is_key_pressed`:
- `engine.KEY_W`, `engine.KEY_A`, `engine.KEY_S`, `engine.KEY_D`
- `engine.KEY_SPACE`
- `engine.KEY_UP`, `engine.KEY_DOWN`, `engine.KEY_LEFT`, `engine.KEY_RIGHT`

---

## 4. Usage Example

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/scripting/lua_state.h"
#include "engine/scripting/script_system.h"

engine::ecs::Registry registry;
engine::scripting::LuaState lua;
lua.RegisterEngineBindings();
lua.BindRegistry(&registry);

auto player = registry.CreateEntity();
registry.AddComponent<engine::ecs::TagComponent>(player, "Player");
registry.AddComponent<engine::ecs::Transform2DComponent>(player);
registry.AddComponent<engine::ecs::ScriptComponent>(player, "scripts/player.lua");

// Inside Application::OnUpdate(float dt):
engine::scripting::ScriptSystem::Update(registry, lua, dt);
registry.FlushDestroyed();
```

Example `scripts/player.lua`:
```lua
function on_create()
  engine.log("Player initialized!")
end

function on_update(dt)
  local speed = 150.0
  if engine.is_key_pressed(engine.KEY_D) then
    engine.move(entity_id, speed * dt, 0)
    engine.play_anim(entity_id, "walk")
  else
    engine.play_anim(entity_id, "idle")
  end

  local goal = engine.find_entity("ExitDoor")
  if goal ~= nil and engine.is_colliding(entity_id, goal) then
    engine.emit("level_complete", tostring(entity_id))
  end
end
```

---

## 5. Invariants, Threading & Memory Ownership

1. **Registry Lifetime**: `LuaState::BindRegistry` stores a non-owning pointer (tracked via `Registry::LifetimeHandle()`). Always call `lua.BindRegistry(nullptr)` before destroying the bound `Registry`.
2. **Automatic Cleanup on Entity Destruction, Hot-Reload & Shutdown**:
   - All Lua callbacks registered via `engine.on`, `engine.on_self`, and `engine.on_entity` are owned by `LuaState`'s internal `EventBridge` and automatically unsubscribed/unreferenced on `ClearEventListeners()` or `~LuaState()`.
   - When reloading an entity script, `CreateOrResetEntityEnv()` clears existing `entity_listeners` (`engine.on_self`, unsubscribing from `Registry::Events()`) and entity-owned timers (`engine.after` / `engine.every`) before re-executing the script and `on_create()`.
   - When a `Registry` is bound via `BindRegistry(&registry)`, `LuaState` hooks `Registry::OnEntityDestroyed` so destroying an entity (including cascading subtree destruction) automatically cleans up both its isolated `_ENV` table and all Lua entity event listeners/timers attached to it.
3. **Isolated Per-VM `SaveState` (`BindSaveState` / `GetSaveState`)**: Each `LuaState` owns an isolated default `SaveState` for `engine.save_int` / `engine.load_int` (no shared function-local static). Call `lua.BindSaveState(&save)` to share an external instance, or `lua.BindSaveState(nullptr)` to revert to the owned default.
4. **Deferred Destruction**: `engine.destroy_entity` calls `Registry::QueueDestroy`, so callers must invoke `registry.FlushDestroyed()` at a safe point in the frame loop.
5. **Single-Threaded VM**: Lua VMs are not thread-safe; execute all `LuaState` and `ScriptSystem` operations on the main thread.

---

## 6. Demo Validation & Related ADRs

```bash
make tut-03
./build/demos/tut_03_lua_hierarchy_events --frames 10

make tut-03
./build/tools/age_runtime --scene demos/editor_samples/level1.scene --frames 10
```

* **Related ADR**: [ADR 0009 - Lua Scripting & Per-Entity `_ENV` Sandboxes](../adr/0009-lua-scripting-and-ecs-bindings.md)
