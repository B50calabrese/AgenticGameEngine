# Tutorial 03: ECS Hierarchy, Lua `_ENV` & `EntityEvents`

* **Source**: [`demos/tutorials/03_lua_hierarchy_events/main.cpp`](../../demos/tutorials/03_lua_hierarchy_events/main.cpp), [`tank.lua`](../../demos/tutorials/03_lua_hierarchy_events/tank.lua), [`turret.lua`](../../demos/tutorials/03_lua_hierarchy_events/turret.lua)
* **Run**: `make tut-03` | Headless: `./build/demos/tut_03_lua_hierarchy_events --frames 5`

This tutorial demonstrates how to compose multi-part entities with **parent-child transform hierarchies**, **isolated per-entity Lua 5.4 scripts**, **bubbling/branching `EntityEvents`**, and **cascading subtree destruction**.

---

## 1. Scene Hierarchy & Event Routing

```mermaid
flowchart TD
    Tank["Tank (Root, tank.lua)"] --> Turret["Turret (Child, turret.lua)"]
    Tank --> Shield["Shield (Child)"]
    Tank --> Moons["Moon1..3 (Children)"]
    Turret --> Barrel["Barrel (Grandchild)"]
    Shield --> Glow["ShieldGlow (Grandchild)"]
```

* Moving `Tank` or rotating `Turret` updates `WorldTransform2DComponent` on every descendant automatically via `TransformHierarchySystem::Update(registry_)`.
* Firing a `"hit"` event at `Barrel` via `EmitUp` bubbles `Barrel -> Turret (observes, returns false) -> Tank (consumes, returns true)`.
* Firing a `"flash"` event at `Tank` via `EmitDown` broadcasts down the tree, pruning any subtree (like `Shield -> ShieldGlow`) when a node consumes the event.

---

## 2. Step-by-Step Implementation

### Step 1: Assemble the Tree with `Hierarchy::SetParent`
Create each entity with a local `Transform2DComponent` and attach parent-child links:

```cpp
engine::ecs::Hierarchy::SetParent(registry_, scene_.turret, scene_.tank);
engine::ecs::Hierarchy::SetParent(registry_, scene_.barrel, scene_.turret);
engine::ecs::Hierarchy::SetParent(registry_, scene_.shield, scene_.tank);
engine::ecs::Hierarchy::SetParent(registry_, scene_.shield_glow, scene_.shield);
```

`Hierarchy::SetParent` rejects self-parenting and cycles automatically.

### Step 2: Drive Root & Child Entities with Isolated Lua `_ENV` Scripts
Attach `ScriptComponent` pointing to `tank.lua` and `turret.lua`. Each entity receives its own isolated `_ENV` table—globals like `speed` in `tank.lua` never collide with `hits_observed` in `turret.lua`.

`tank.lua`:
```lua
speed = 210.0

function on_create()
  engine.on_self("hit", function(payload, target)
    engine.emit("route_step", "Tank[CONSUMED dmg=" .. payload .. "]")
    return true -- Consume bubbled hit at root Tank
  end)
end

function on_update(dt)
  local dx, dy = 0.0, 0.0
  if engine.is_action_pressed("move_left") then dx = dx - 1.0 end
  if engine.is_action_pressed("move_right") then dx = dx + 1.0 end
  if dx ~= 0.0 or dy ~= 0.0 then
    engine.move(entity_id, dx * speed * dt, dy * speed * dt)
  end
end
```

> [!IMPORTANT]
> Always declare `function on_update(dt)` with a single `dt` parameter (never `entity_id, dt`). `ScriptSystem` injects `entity_id` and `dt` into `_ENV` before invoking the callback; adding `entity_id` as a formal parameter shadows `_ENV.entity_id` with `nil`.

### Step 3: Route Events (`EmitUp` / `EmitDown`) & Cascade Destroy
* `registry_.Events().EmitUp(registry_, scene_.barrel, "hit", "25")` walks ancestors until a listener returns `true`.
* `registry_.Events().EmitDown(registry_, scene_.tank, "flash", "cyan")` traverses children pre-order, skipping descendants of any consuming node.
* Pressing `X` calls `registry_.QueueDestroy(scene_.turret)` + `registry_.FlushDestroyed()`, which automatically cascades post-order to destroy `Barrel` and clean up Lua `_ENV` listeners for both entities.

---

## 3. Key Invariants & Pitfalls
* **Run `TransformHierarchySystem::Update(registry_)` after scripting/movement**: Any movement applied by Lua (`engine.move`) or C++ updates local `Transform2DComponent`; `TransformHierarchySystem::Update` recomputes `WorldTransform2DComponent` for rendering.
* **Clear listeners on scene reset/shutdown**: Call `lua_.ClearEventListeners()` before replacing `registry_` or shutting down so Lua callbacks never fire against stale registries.
* **Check `engine.find_entity(tag)` for `nil`**: In Lua, missing entities return `nil`, not `0`.

---

## 4. Suggested Exercises
1. Edit `tank.lua` while the demo is running (`make tut-03`) to change `speed = 350.0` and save—`ScriptSystem` hot-reloads the script automatically.
2. Add a second turret child attached to `Tank` and verify `EmitDown` reaches it independently of the first turret.

**Next**: [Tutorial 04: Tilemap, Greedy Colliders & 2D Lighting](04_tilemap_and_lighting.md)
