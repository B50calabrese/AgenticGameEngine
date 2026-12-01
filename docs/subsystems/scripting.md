# Scripting Subsystem (Lua)

The **Scripting** subsystem (`engine::scripting`) embeds **Lua 5.4** behind an RAII C++ wrapper (`LuaState`) with zero Lua header leakage into downstream consumers, per-entity isolated `_ENV` sandboxes (`LUA-03`), `EventBus` pub/sub bindings, input action queries, and `ScriptSystem` for ECS-driven script execution with live file hot-reloading.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/scripting/lua_state.h`, `include/engine/scripting/script_system.h`
* **Internal Source**: `src/engine/scripting/lua_state.cpp`, `src/engine/scripting/script_system.cpp`
* **Tests**: `tests/lua_test.cpp`

---

## 1. Architectural Role & Responsibilities

- **Header Isolation**: Wraps `lua_State*` via forward declaration in `lua_state.h` so downstream game projects never include Lua C headers.
- **Per-Entity `_ENV` Sandboxing (`LUA-03`)**: Each scripted entity runs inside its own Lua environment table (`{ __index = _G }`) attached as upvalue 1 (`_ENV`) of its loaded chunk. Script-defined globals (`on_create`, `on_update`, state variables) are isolated per entity and never collide, while standard libraries and `engine.*` remain accessible.
- **ECS & Engine Bridge**: Exposes rendering, raw/action input, `EventBus` messaging, ECS transform/physics, audio, animation, and save-state hooks through the global Lua `engine` table.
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
| `CallEntityFunction` | `bool CallEntityFunction(std::uint32_t entity_id, const std::string& name, std::string* out_error = nullptr)` | Calls a zero-argument function inside `entity_id`'s `_ENV` using raw table lookup (`lua_rawget`) so global functions cannot leak across entities. |
| `SetEntityNumber` | `void SetEntityNumber(std::uint32_t entity_id, const std::string& name, double value)` | Sets a numeric variable inside `entity_id`'s isolated `_ENV`. |
| `GetEntityNumber` | `double GetEntityNumber(std::uint32_t entity_id, const std::string& name, double default_val = 0.0) const` | Reads a numeric variable from `entity_id`'s isolated `_ENV` (returns `default_val` if absent or non-numeric). |
| `DestroyEntityEnv` | `void DestroyEntityEnv(std::uint32_t entity_id)` | Releases the registry reference for `entity_id`'s isolated `_ENV` table. |
| `ClearEventListeners` | `void ClearEventListeners()` | Unsubscribes all Lua `engine.on(...)` callbacks from `EventBus::Global()` and releases their Lua registry references. |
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
2. Checks `std::filesystem::last_write_time(script.script_path)`. If `!script.initialized` or the timestamp differs from `script.last_write_time`, loads the file into the entity's isolated environment via `lua.LoadEntityScript(entity, script.script_path, &err)`, updates `initialized` and `last_write_time`, injects `entity_id` and `dt` via `lua.SetEntityNumber(...)`, and invokes `lua.CallEntityFunction(entity, "on_create")` (logging errors via `ENGINE_LOG_ERROR` on load failure).
3. Updates `entity_id` and `dt` in the entity's `_ENV` via `lua.SetEntityNumber(...)` and invokes `lua.CallEntityFunction(entity, "on_update")`.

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
| `engine.find_entity` | `engine.find_entity(tag) -> entity_id` | Finds an entity whose `TagComponent::tag` equals `tag` (`0` if not found). |
| `engine.destroy_entity` | `engine.destroy_entity(entity_id)` | Queues `entity_id` for deferred destruction via `Registry::QueueDestroy`. |
| `engine.is_colliding` | `engine.is_colliding(entity_a, entity_b) -> bool` | Performs an AABB overlap test between two entities possessing both `Transform2DComponent` and `BoxCollider2DComponent` (including triggers). |
| `engine.play_anim` | `engine.play_anim(entity_id, clip_name)` | Switches `SpriteComponent::current_clip` to `clip_name` (if present in `clips` and not already active), copies the clip to `animation`, and calls `Reset()`. |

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

// Inside the frame loop:
engine::scripting::ScriptSystem::Update(registry, lua, dt);
registry.FlushDestroyed();
```

Example `scripts/player.lua`:
```lua
function on_create()
  engine.log("Player initialized!")
end

function on_update()
  local speed = 150.0
  if engine.is_key_pressed(engine.KEY_D) then
    engine.move(entity_id, speed * dt, 0)
    engine.play_anim(entity_id, "walk")
  else
    engine.play_anim(entity_id, "idle")
  end
end
```

---

## 5. Invariants, Threading & Memory Ownership

1. **Registry Lifetime**: `LuaState::BindRegistry` stores a non-owning pointer. Always call `lua.BindRegistry(nullptr)` before destroying the bound `Registry`.
2. **Automatic RAII Listener Cleanup**: All Lua callbacks registered via `engine.on(...)` are owned by `LuaState`'s internal `EventBridge`. Destroying `LuaState` (or calling `ClearEventListeners()`) automatically unsubscribes every listener from `EventBus::Global()` and releases its Lua registry reference, preventing dangling `lua_State*` callbacks.
3. **Entity Environment Cleanup**: Call `lua.DestroyEntityEnv(entity_id)` when destroying scripted entities if the `LuaState` outlives them, to release their `_ENV` registry tables promptly.
4. **Deferred Destruction**: `engine.destroy_entity` calls `Registry::QueueDestroy`, so callers must invoke `registry.FlushDestroyed()` at a safe point in the frame loop.
5. **Single-Threaded VM**: Lua VMs are not thread-safe; execute all `LuaState` and `ScriptSystem` operations on the main thread.

---

## 6. Demo Validation

```bash
make lua-demo
./build/demos/lua_demo --frames 10

make ecs-lua-demo
./build/demos/ecs_lua_demo --frames 10

# Milestone 11 Foundations Demo (demos/m11_demo/main.cpp):
# Isolated per-entity _ENV scripts, EventBus pub/sub, and input actions
make m11-demo
./build/demos/m11_demo --frames 10
```
