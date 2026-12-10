# Tutorial 02: ECS, Physics2D & `Camera2D`

* **Source**: [`demos/tutorials/02_ecs_physics_camera/main.cpp`](../../demos/tutorials/02_ecs_physics_camera/main.cpp)
* **Run**: `make tut-02` | Headless: `./build/demos/tut_02_ecs_physics_camera --frames 5`

This tutorial wires together the **ECS Registry**, **2D AABB Physics with collision layers/masks**, **entity-scoped `trigger_enter` events**, **`Camera2D` smooth follow + trauma shake**, and **`StatsOverlay`**.

---

## 1. Architecture & Data Flow

```mermaid
flowchart LR
    Input["Input Actions -> RigidBody2DComponent::velocity"] --> Phys["StepPhysics2D(registry_, dt)"]
    Phys -->|trigger_enter| Events["EntityEvents -> QueueDestroy(gem) + Camera2D::AddTrauma"]
    Events --> Flush["registry_.FlushDestroyed()"]
    Flush --> Cam["Camera2DSystem::Update(registry_, dt)"]
    Cam --> Render["GetViewProjection(*cam) -> Draw Sprites + StatsOverlay"]
```

---

## 2. Step-by-Step Implementation

### Step 1: Define Collision Bitmask Layers
Use power-of-two bitmasks on `BoxCollider2DComponent::layer` and `BoxCollider2DComponent::mask` so solid walls block the player while collectible gems act as non-blocking triggers (`is_trigger = true`):

```cpp
constexpr std::uint32_t kLayerWorld  = 0x01u;
constexpr std::uint32_t kLayerPlayer = 0x02u;
constexpr std::uint32_t kLayerGem    = 0x04u;
```

Attach `RigidBody2DComponent` + `BoxCollider2DComponent` to the player with `mask = kLayerWorld | kLayerGem`.

### Step 2: Subscribe to `"trigger_enter"` via `EntityEvents`
`StepPhysics2D` emits `"trigger_enter"` on `registry_.Events()` (passing the other `EntityId` as `ev.payload`) the frame two trigger-enabled colliders begin overlapping. Never destroy entities directly inside an event/view callback—queue destruction and flush after the step:

```cpp
registry_.Events().Subscribe(
    player_, "trigger_enter", [this](engine::ecs::EntityEvent& ev) {
      if (ev.payload.empty()) {
        return;
      }
      const auto other = static_cast<engine::ecs::EntityId>(std::stoull(ev.payload));
      if (registry_.IsAlive(other)) {
        registry_.QueueDestroy(other);
        ++gems_collected_;
        if (auto* cam = registry_.TryGetComponent<engine::renderer::Camera2DComponent>(camera_)) {
          cam->AddTrauma(0.55f);
        }
      }
    });
```

### Step 3: Configure `Camera2DComponent` Follow, Deadzone & Bounds
Attach `Camera2DComponent` to a dedicated camera entity (`camera_`) targeting `player_`:

```cpp
auto& cam = registry_.AddComponent<engine::renderer::Camera2DComponent>(camera_);
cam.position = {480.0f, 270.0f};
cam.target = player_;
cam.follow_smoothing = 6.0f;
cam.deadzone = {48.0f, 32.0f};
cam.clamp_to_bounds = true;
cam.bounds_min = {0.0f, 0.0f};
cam.bounds_max = {1280.0f, 900.0f};
```

### Step 4: Step Physics -> Flush -> Update Camera -> Render
Keep the frame update order strict so the camera tracks the resolved post-collision position and destroyed gems are gone before rendering:

```cpp
engine::physics::StepPhysics2D(registry_, dt);
registry_.FlushDestroyed();
engine::renderer::Camera2DSystem::Update(registry_, dt);
```

In `OnRender(width, height)`, update `cam->viewport_width` / `viewport_height`, begin a world-space batch with `Camera2DSystem::GetViewProjection(*cam)`, and then switch to screen-space `BeginBatch(width, height, false)` for the HUD and `stats_.Render(width, height, font_)`.

---

## 3. Key Invariants & Pitfalls
* **Call `ResetPhysicsContacts(registry_)` on init/reset/shutdown**: Contact pair caches are keyed by registry address; resetting them prevents stale `"collision_exit"` / `"trigger_exit"` events when restarting a level.
* **Use `engine::ecs::kNullEntity`**: Initialize all entity handles (`player_`, `camera_`) to `engine::ecs::kNullEntity` and guard lookups with `registry_.IsAlive(...)` / `TryGetComponent<T>()`.
* **Deferred destruction**: Always call `registry_.QueueDestroy(...)` inside physics or ECS callbacks and `registry_.FlushDestroyed()` afterward.

---

## 4. Suggested Exercises
1. Subscribe to `"collision_enter"` on `player_` to flash the player sprite color briefly when bumping into a solid wall.
2. Bind `Q` / `E` to adjust `cam->zoom` between `0.6f` and `2.0f` and observe `clamp_to_bounds` automatically adapt.

**Next**: [Tutorial 03: Hierarchy, Lua `_ENV` & `EntityEvents`](03_lua_hierarchy_events.md)
