# Scripting Subsystem (Lua)

The **Scripting** subsystem (`engine::scripting`) embeds **Lua 5.4** behind an RAII C++ wrapper (`LuaState`) with zero Lua header leakage into downstream consumers, paired with `ScriptSystem` for ECS-driven script execution and live file hot-reloading.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/scripting/lua_state.h`, `include/engine/scripting/script_system.h`
* **Internal Source**: `src/engine/scripting/lua_state.cpp`, `src/engine/scripting/script_system.cpp`
* **Tests**: `tests/lua_test.cpp`

---

## 1. Architectural Role & Responsibilities

- **Isolation**: Wraps `lua_State*` via forward declaration in `lua_state.h` so downstream game projects never include Lua C headers.
- **ECS & Engine Bridge**: Exposes rendering, input, ECS transform/physics, audio, animation, and save-state hooks through the global Lua `engine` table.
- **Hot-Reloading**: `ScriptSystem` tracks filesystem modification timestamps on `ScriptComponent::script_path` and automatically reloads modified Lua scripts at runtime.

---

## 2. Public API & Key Classes

### A. `LuaState` (`include/engine/scripting/lua_state.h`)

RAII move-only wrapper around a Lua 5.4 virtual machine (`luaL_newstate` + `luaL_openlibs`).

| Method | Signature | Description |
| :--- | :--- | :--- |
| `ExecuteString` | `bool ExecuteString(const std::string& code, std::string* out_error = nullptr)` | Compiles and executes a Lua source string. Returns `false` and populates `out_error` on failure. |
| `ExecuteFile` | `bool ExecuteFile(const std::string& path, std::string* out_error = nullptr)` | Loads and executes a `.lua` file from disk. |
| `CallFunction` | `bool CallFunction(const std::string& name, std::string* out_error = nullptr)` | Calls a zero-argument global Lua function by name via `lua_pcall`. |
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
2. Checks `std::filesystem::last_write_time(script.script_path)`. If `!script.initialized` or the timestamp differs from `script.last_write_time`, executes the file via `lua.ExecuteFile(...)`, updates `initialized` and `last_write_time`, and invokes the global Lua `on_create()` hook (logging errors via `ENGINE_LOG_ERROR` on failure).
3. Sets Lua globals `dt` and `entity_id` for the current entity and invokes `on_update()`.

---

## 3. Engine Bindings (`engine.*`)

Calling `lua.RegisterEngineBindings()` creates the global `engine` table with the following functions and constants. Hooks marked **(Registry)** require a non-null registry bound via `lua.BindRegistry(&registry)`.

### Core, Rendering & Input
| Lua Hook | Signature | Description |
| :--- | :--- | :--- |
| `engine.log` | `engine.log(msg)` | Logs `[Lua] <msg>` via `ENGINE_LOG_INFO`. |
| `engine.draw_quad` | `engine.draw_quad(x, y, w, h [, r, g, b, a])` | Submits a colored quad to `PrimitiveRenderer::DrawQuad` (RGBA default `1.0`). |
| `engine.draw_circle` | `engine.draw_circle(x, y, radius [, r, g, b, a])` | Submits a colored circle to `PrimitiveRenderer::DrawCircle` (RGBA default `1.0`). |
| `engine.is_key_pressed` | `engine.is_key_pressed(key_code) -> bool` | Polls `engine::input::Input::IsKeyPressed`. |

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
2. **Deferred Destruction**: `engine.destroy_entity` calls `Registry::QueueDestroy`, so callers must invoke `registry.FlushDestroyed()` at a safe point in the frame loop.
3. **Single-Threaded VM**: Lua VMs are not thread-safe; execute all `LuaState` and `ScriptSystem` operations on the main thread.

---

## 6. Demo Validation

```bash
make lua-demo
./build/demos/lua_demo --frames 10

make ecs-lua-demo
./build/demos/ecs_lua_demo --frames 10
```
