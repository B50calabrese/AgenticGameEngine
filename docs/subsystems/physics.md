# Physics Subsystem (2D)

The **Physics** subsystem (`engine::physics`) provides lightweight 2D kinematics, gravity integration, layer/mask-filtered Axis-Aligned Bounding Box (AABB) collision resolution, edge-triggered contact events, and spatial queries integrated directly with the ECS `Registry`.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/physics/physics_2d.h`, `include/engine/ecs/components.h`
* **Internal Source**: `src/engine/physics/physics_2d.cpp`
* **Tests**: `tests/physics_test.cpp`, `tests/m13_test.cpp`

---

## 1. Architectural Role & Responsibilities

`engine::physics` operates as a stateless ECS system over entities possessing `Transform2DComponent`, `RigidBody2DComponent`, and `BoxCollider2DComponent`. It is responsible for:
- Integrating linear velocity and vertical gravity into 2D entity positions each step.
- Collecting all solid (non-trigger) `BoxCollider2DComponent` bounds in world space.
- Resolving layer/mask-matching AABB overlaps along the minimum penetration axis for dynamic rigid bodies and zeroing the blocked velocity component.
- Emitting edge-triggered `"collision_enter"`, `"collision_exit"`, `"trigger_enter"`, and `"trigger_exit"` events via `Registry::Events()`.
- Providing deterministic spatial queries (`Raycast2D`, `OverlapCircle`, `OverlapBox`).

---

## 2. Public API & Key Components

### A. Simulation & Spatial Query Functions (`include/engine/physics/physics_2d.h`)

```cpp
namespace engine::physics {

struct RaycastHit2D {
  bool hit = false;
  engine::ecs::EntityId entity = engine::ecs::kNullEntity;
  engine::math::Vector2 point{0.0f, 0.0f};
  engine::math::Vector2 normal{0.0f, 0.0f};
  float distance = 0.0f;
};

void StepPhysics2D(engine::ecs::Registry& registry, float dt);

void ResetPhysicsContacts(const engine::ecs::Registry& registry);

RaycastHit2D Raycast2D(const engine::ecs::Registry& registry, const engine::math::Vector2& origin,
                       const engine::math::Vector2& direction, float max_distance,
                       std::uint32_t mask = 0xFFFFFFFFu,
                       engine::ecs::EntityId ignore = engine::ecs::kNullEntity);

std::vector<engine::ecs::EntityId> OverlapCircle(const engine::ecs::Registry& registry,
                                                 const engine::math::Vector2& center, float radius,
                                                 std::uint32_t mask = 0xFFFFFFFFu);

std::vector<engine::ecs::EntityId> OverlapBox(const engine::ecs::Registry& registry,
                                              const engine::math::Vector2& min_pt,
                                              const engine::math::Vector2& max_pt,
                                              std::uint32_t mask = 0xFFFFFFFFu);

}  // namespace engine::physics
```

`StepPhysics2D` executes one simulation step of duration `dt` (seconds):
1. **Velocity & Gravity Integration**: For every entity with `Transform2DComponent` and `RigidBody2DComponent` where `!rb.is_kinematic`:
   - Applies gravity: `rb.velocity.y -= 400.0f * rb.gravity_scale * dt;`
   - Integrates position: `tf.position.x += rb.velocity.x * dt;` and `tf.position.y += rb.velocity.y * dt;`
2. **Solid AABB Resolution**: Collects world-space AABBs (`position + offset`, `size`) for every `Transform2DComponent` + `BoxCollider2DComponent`. Dynamic non-trigger bodies resolve overlaps against matching solid colliders (`(A.layer & B.mask) && (B.layer & A.mask)`) along the axis of minimum overlap (`ox < oy` separates X; otherwise Y) and zero the blocked velocity axis.
3. **Contact Events**: Tracks active overlapping pairs per `Registry` and emits `"collision_enter"` / `"collision_exit"` (solid) and `"trigger_enter"` / `"trigger_exit"` (when either collider has `is_trigger == true`) via `registry.Events().EmitTo(...)` with the other `EntityId` encoded in `payload`. Call `ResetPhysicsContacts(registry)` when resetting a scene in-place without destroying the `Registry`.

### B. `RigidBody2DComponent` (`include/engine/ecs/components.h`)

| Field | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `velocity` | `engine::math::Vector2` | `{0.0f, 0.0f}` | Linear velocity in units per second. |
| `gravity_scale` | `float` | `0.0f` | Multiplier applied to the base gravity acceleration (`-400.0f` units/s² along Y). |
| `drag` | `float` | `0.0f` | Linear drag coefficient reserved for damping configurations. |
| `is_kinematic` | `bool` | `false` | When `true`, skips velocity/gravity integration and dynamic collision push-out. |

### C. `BoxCollider2DComponent` (`include/engine/ecs/components.h`)

| Field | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `size` | `engine::math::Vector2` | `{32.0f, 32.0f}` | Width and height of the axis-aligned bounding box. |
| `offset` | `engine::math::Vector2` | `{0.0f, 0.0f}` | Local offset added to `Transform2DComponent::position` to compute world-space AABB origin. |
| `is_trigger` | `bool` | `false` | When `true`, excluded from solid push-out and emits `"trigger_enter"` / `"trigger_exit"` events via `Registry::Events()`. |
| `layer` | `std::uint32_t` | `0x00000001u` | Bitmask identifying which collision layer(s) this collider belongs to. |
| `mask` | `std::uint32_t` | `0xFFFFFFFFu` | Bitmask specifying which layers this collider interacts with (`(A.layer & B.mask) && (B.layer & A.mask)`). |

---

## 3. Usage Example (Layers, Triggers & Spatial Queries)

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/physics/physics_2d.h"

constexpr std::uint32_t kLayerWorld = 1u << 0;
constexpr std::uint32_t kLayerPlayer = 1u << 1;
constexpr std::uint32_t kLayerSensor = 1u << 2;

engine::ecs::Registry registry;

// Dynamic player colliding with World & Sensor layers
auto player = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    player, engine::math::Vector2{100.0f, 200.0f});
auto& rb = registry.AddComponent<engine::ecs::RigidBody2DComponent>(player);
rb.gravity_scale = 1.0f;
auto& player_bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
    player, engine::math::Vector2{32.0f, 32.0f});
player_bc.layer = kLayerPlayer;
player_bc.mask = kLayerWorld | kLayerSensor;

// Static floor collider
auto floor = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    floor, engine::math::Vector2{0.0f, 0.0f});
auto& floor_bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
    floor, engine::math::Vector2{800.0f, 32.0f});
floor_bc.layer = kLayerWorld;

// Trigger zone listening for overlap enter/exit events
auto checkpoint = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    checkpoint, engine::math::Vector2{240.0f, 32.0f});
auto& trig = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
    checkpoint, engine::math::Vector2{48.0f, 64.0f});
trig.is_trigger = true;
trig.layer = kLayerSensor;
trig.mask = kLayerPlayer;

registry.Events().Subscribe(checkpoint, "trigger_enter", [](engine::ecs::EntityEvent& ev) {
  ENGINE_LOG_INFO("Entered checkpoint, other entity = " + ev.payload);
});

// Step physics in OnUpdate(dt)
engine::physics::StepPhysics2D(registry, 1.0f / 60.0f);

// Cast a downward ground-check ray ignoring the player
auto hit = engine::physics::Raycast2D(
    registry, {116.0f, 216.0f}, {0.0f, -1.0f}, 250.0f, kLayerWorld, player);
if (hit.hit) {
  // hit.entity, hit.point, hit.normal, hit.distance
}

// Find entities inside a radius or box
auto nearby = engine::physics::OverlapCircle(registry, {116.0f, 216.0f}, 64.0f, kLayerSensor);
auto in_box = engine::physics::OverlapBox(registry, {0.0f, 0.0f}, {300.0f, 100.0f}, kLayerWorld);
(void)nearby;
(void)in_box;
```

---

## 4. Invariants, Threading & Memory Ownership

1. **Main-Thread Execution**: `StepPhysics2D` mutates `Transform2DComponent` and `RigidBody2DComponent` pools directly and must be invoked on the simulation thread without concurrent structural edits to the `Registry`.
2. **Contact Pair Cache**: `StepPhysics2D` tracks active overlapping collider pairs per `Registry` to fire edge-triggered `enter`/`exit` entity events. Call `ResetPhysicsContacts(registry)` whenever clearing or resetting a scene in-place without destroying the `Registry`.
3. **Static vs. Dynamic Colliders**: Static geometry only needs `Transform2DComponent` and `BoxCollider2DComponent` (`is_trigger = false`). Kinematic moving obstacles can add `RigidBody2DComponent` with `is_kinematic = true`.
4. **Coordinate Convention**: Positive Y is upward; gravity applies `-400.0f * gravity_scale * dt` to `velocity.y`.

---

## 5. Demo Validation & Related ADRs

```bash
make tut-02
./build/demos/tut_02_ecs_physics_camera --frames 10

make tech-ui-physics
./build/demos/tech_ui_camera_physics --frames 10

make game-platformer
./build/demos/game_platformer --frames 10

make game-adventure
./build/demos/game_action_adventure --frames 10
```

* **Related ADRs**: [ADR 0010 - 2D Physics & Collision Model](../adr/0010-2d-physics-and-collision-model.md), [ADR 0014 - Responsive UI, Physics Queries & Camera2D](../adr/0014-responsive-ui-physics-queries-and-camera2d.md)
