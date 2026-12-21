# Lua Scripting Reference

All entity scripts execute in Lua 5.4 inside isolated per-entity `_ENV` sandboxes managed by `engine::scripting::LuaState` and updated each tick by `engine::scripting::ScriptSystem::Update(registry, lua, dt)`.

---

## 1. Entity Script Lifecycle

When an entity has a `ScriptComponent` pointing to a `.lua` file:

* **`on_create()`**: Called once when the script first loads and whenever `ScriptSystem` detects a file timestamp modification (hot-reload).
* **`on_update(dt)`**: Called every frame with `dt` (seconds) passed as the single function argument.
* **`_ENV` Injected Variables**: `ScriptSystem` sets `entity_id` and `dt` inside each entity's isolated `_ENV` before invoking `on_create()` and `on_update(dt)`.

> **Rule (`on_update(dt)`)**: Always declare `function on_update(dt)` with a single `dt` parameter — **never** include `entity_id` in the parameter list. Adding an extra parameter causes Lua to shadow the `_ENV`-injected `entity_id` with `nil`.

---

## 2. `engine.*` API Reference

All functions live in the global `engine` table populated by `LuaState::RegisterEngineBindings()`. Functions marked **(Registry)** require a bound ECS registry (`lua.BindRegistry(&registry)`).

### Core, Rendering, Input & Global Events

| Function | Arguments | Return Value(s) | Notes |
| :--- | :--- | :--- | :--- |
| `engine.log` | `(msg)` | `nil` | Logs `[Lua] <msg>` via `ENGINE_LOG_INFO`. |
| `engine.draw_quad` | `(x, y, w, h [, r, g, b, a])` | `nil` | Draws a colored quad (`r,g,b,a` default to `1.0`). |
| `engine.draw_circle` | `(x, y, radius [, r, g, b, a])` | `nil` | Draws a filled circle (`r,g,b,a` default to `1.0`). |
| `engine.is_key_pressed` | `(key_code)` | `bool` | Checks `Input::IsKeyPressed` using `engine.KEY_*`. |
| `engine.is_action_pressed` | `(action_name)` | `bool` | True while bound key/gamepad action is held. |
| `engine.is_action_just_pressed` | `(action_name)` | `bool` | True only on rising edge frame. |
| `engine.is_action_just_released` | `(action_name)` | `bool` | True only on falling edge frame. |
| `engine.emit` | `(event_name [, payload])` | `nil` | Emits on `EventBus::Global()` (`payload` defaults to `""`). |
| `engine.on` | `(event_name, callback)` | `nil` | Subscribes `callback(payload)` to `EventBus::Global()`. |

### ECS, Physics & Animation **(Registry)**

| Function | Arguments | Return Value(s) | Notes |
| :--- | :--- | :--- | :--- |
| `engine.set_position` | `(entity_id, x, y)` | `nil` | Sets `Transform2DComponent::position`. |
| `engine.get_position` | `(entity_id)` | `x, y` | Returns `0, 0` if missing or unbound. |
| `engine.move` | `(entity_id, dx, dy)` | `nil` | Adds `(dx, dy)` to `Transform2DComponent::position`. |
| `engine.set_velocity` | `(entity_id, vx, vy)` | `nil` | Sets `RigidBody2DComponent::velocity`. |
| `engine.get_velocity` | `(entity_id)` | `vx, vy` | Returns `0, 0` if missing or unbound. |
| `engine.find_entity` | `(tag)` | `entity_id \| nil` | Matches `TagComponent::tag`; returns **`nil`** if missing or unbound (never `0`). |
| `engine.destroy_entity` | `(entity_id)` | `nil` | Queues deferred destruction (`Registry::QueueDestroy`). |
| `engine.is_colliding` | `(entity_a, entity_b)` | `bool` | AABB overlap check across `BoxCollider2DComponent`. |
| `engine.play_anim` | `(entity_id, clip_name [, force_restart])` | `bool` | Plays clip on `SpriteComponent` (`force_restart` defaults `false`). |
| `engine.get_anim` | `(entity_id)` | `string` | Current clip name, or `""` if none/unbound. |
| `engine.raycast` | `(ox, oy, dx, dy, max_dist [, mask])` | `hit [, entity_id, hx, hy, dist]` | `Raycast2D` query (`mask` defaults `0xFFFFFFFF`). |
| `engine.overlap_circle` | `(cx, cy, radius [, mask])` | `table` | 1-indexed array of hitting `EntityId`s (`mask` defaults `0xFFFFFFFF`). |

### Hierarchy & Entity Events **(Registry)**

| Function | Arguments | Return Value(s) | Notes |
| :--- | :--- | :--- | :--- |
| `engine.set_parent` | `(child, parent [, keep_world])` | `bool` | Attaches `child` under `parent` (`keep_world` defaults `false`). |
| `engine.clear_parent` | `(child [, keep_world])` | `nil` | Detaches `child` into a root entity. |
| `engine.get_parent` | `(entity_id)` | `parent_id \| nil` | Returns parent `EntityId`, or `nil` if root/unbound. |
| `engine.get_children` | `(entity_id)` | `table` | 1-indexed array of direct child `EntityId`s. |
| `engine.get_world_position` | `(entity_id)` | `x, y` | Computes world position via `Hierarchy::ComputeWorldTransform`. |
| `engine.on_self` | `(event_name, callback)` | `nil` | Subscribes `callback(payload, target_id)` on current entity; returning truthy consumes event. |
| `engine.on_entity` | `(entity_id, event_name, callback)` | `nil` | Subscribes `callback(payload, target_id)` on `entity_id`; returning truthy consumes event. |
| `engine.emit_to` | `(target_id, event_name [, payload])` | `bool` | Direct `EntityEvents::EmitTo`; returns whether consumed. |
| `engine.emit_up` | `(target_id, event_name [, payload])` | `bool` | Bubbles up ancestors via `EmitUp`; stops if consumed. |
| `engine.emit_down` | `(root_id, event_name [, payload])` | `bool` | Broadcasts down subtree via `EmitDown`; prunes consumed subtrees. |

### Audio & Save State

| Function | Arguments | Return Value(s) | Notes |
| :--- | :--- | :--- | :--- |
| `engine.play_sfx` | `(path [, volume])` | `nil` | Loads sound and plays SFX (`volume` defaults `1.0`). |
| `engine.play_music` | `(path, loop [, volume])` | `nil` | Starts looping or one-shot music stream (`volume` defaults `1.0`). |
| `engine.stop_music` | `()` | `nil` | Stops active background music. |
| `engine.save_int` | `(key, value)` | `nil` | Stores integer in Lua scripting `SaveState`. |
| `engine.load_int` | `(key [, default_val])` | `int` | Reads integer from `SaveState` (`default_val` defaults `0`). |

### Key Constants

* `engine.KEY_W`, `engine.KEY_A`, `engine.KEY_S`, `engine.KEY_D`
* `engine.KEY_SPACE`
* `engine.KEY_UP`, `engine.KEY_DOWN`, `engine.KEY_LEFT`, `engine.KEY_RIGHT`

---

## 2a. Built-In Engine Events Emitted to Entity Listeners

Systems emit the following events on `Registry::Events()` (receivable in Lua via `engine.on_self(event_name, function(payload, target) ... end)`):

| Event Name | Emitter | `payload` | Notes |
| :--- | :--- | :--- | :--- |
| `"anim_frame"` | `ecs::AnimationSystem::Update` | `SpriteFrame::event_name` (or frame index string if `emit_unnamed_frame_events == true`) | Emitted directly to the entity via `EmitTo`. |
| `"anim_finished"` | `ecs::AnimationSystem::Update` | Finished clip name | Emitted directly on non-looping clip completion (after `next_clip` transition). |
| `"collision_enter"` | `physics::StepPhysics2D` | Other `EntityId` as string | Emitted on solid contact start between matching layer/mask pairs. |
| `"collision_exit"` | `physics::StepPhysics2D` | Other `EntityId` as string | Emitted when a previously active solid contact separates. |
| `"trigger_enter"` | `physics::StepPhysics2D` | Other `EntityId` as string | Emitted when overlap starts with `is_trigger == true`. |
| `"trigger_exit"` | `physics::StepPhysics2D` | Other `EntityId` as string | Emitted when overlap ends with `is_trigger == true`. |

> **CLI Scaffolding**: Run `python3 tools/age_cli/age_tool.py scaffold-lua --name Hero --preset actor` (or `hierarchy-node`, `trigger`) to generate grounded script skeletons (see [`tools/age_cli/README.md`](../../tools/age_cli/README.md)).

---

## 3. Copy-Pasteable Example (`enemy.lua`)

```lua
local patrol_dir = 1.0
local speed = 90.0

function on_create()
  engine.on_self("hit", function(payload, target)
    engine.log("Hit payload=" .. payload .. " target=" .. tostring(target))
    engine.play_sfx("sfx/hit.wav", 0.8)
    return true  -- consume bubbling/branching event
  end)
end

function on_update(dt)
  local x, y = engine.get_position(entity_id)
  if x > 700 then
    patrol_dir = -1.0
  elseif x < 160 then
    patrol_dir = 1.0
  end

  engine.move(entity_id, patrol_dir * speed * dt, 0)
  engine.play_anim(entity_id, "run")

  local player = engine.find_entity("Hero")
  if player ~= nil and engine.is_colliding(entity_id, player) then
    engine.emit_to(player, "damage", "10")
  end
end
```

---

## 4. `.lua` Tileset Data Definitions (`TilesetLoader`)

`engine::renderer::tilemap::TilesetLoader` (`include/engine/renderer/tileset_loader.h`) can load reusable tileset metadata, atlas UV slicing parameters, and cardinal autotile rules from standalone `.lua` data scripts via `TilesetLoader::LoadFromFile(path, &tileset, &error, options)` or `TilesetLoader::LoadFromString(...)`.

* Scripts execute in an isolated short-lived Lua 5.4 sandbox (`base`, `math`, `table`, `string` only; no `io`, `os`, `package`, `dofile`, or `loadfile`).
* Scripts may either `return { ... }` or assign a global `tileset = { ... }` table.
* `texture` paths are resolved and cached via `AssetManager::ResolvePath` and `AssetManager::GetTexture`.

```lua
return {
  name = "dungeon",
  texture = "assets/textures/dungeon_tiles.png",
  tile_size = 16,          -- sets default tile_width and tile_height
  columns = 8,
  rows = 4,
  margin = 1,              -- outer atlas margin in pixels
  spacing = 2,             -- inter-tile spacing in pixels
  half_texel_inset = true, -- inset UVs by 0.5 px to avoid atlas bleeding
  solid_tiles = { 1, 2 },
  tile_colors = {
    [1] = { 0.35, 0.40, 0.50, 1.0 },
  },
  tiles = {
    [2] = {
      name = "lava_brick",
      flags = { "solid", "hazard" }, -- bitmask or names: "solid"|"one_way"|"hazard"|"trigger"|"climbable"
      layer = 4,
      mask = 15,
      shape = "custom_box", -- "none" | "full_box" | "one_way_top" | "custom_box"
      collider = { x = 2, y = 4, w = 12, h = 8 },
    },
  },
  autotiles = {
    [10] = {
      default_tile = 11,
      masks = { [0] = 11, [15] = 12 }, -- 4-bit N(1)/E(2)/S(4)/W(8) masks
    },
  },
}
```
