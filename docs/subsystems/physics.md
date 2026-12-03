# Physics Subsystem (2D)

The **Physics** subsystem (`engine::physics`) provides lightweight 2D kinematics, gravity integration, and solid Axis-Aligned Bounding Box (AABB) collision resolution integrated directly with the ECS `Registry`.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/physics/physics_2d.h`, `include/engine/ecs/components.h`
* **Internal Source**: `src/engine/physics/physics_2d.cpp`
* **Tests**: Validated via `tests/ecs_test.cpp` and gameplay demos (`action-adventure`, `editor`)

---

## 1. Architectural Role & Responsibilities

`engine::physics` operates as a stateless ECS system over entities possessing `Transform2DComponent`, `RigidBody2DComponent`, and `BoxCollider2DComponent`. It is responsible for:
- Integrating linear velocity and vertical gravity into 2D entity positions each step.
- Collecting all solid (non-trigger) `BoxCollider2DComponent` bounds in world space.
- Resolving AABB overlaps along the minimum penetration axis for dynamic rigid bodies and zeroing the blocked velocity component.

---

## 2. Public API & Key Components

### A. `StepPhysics2D` (`include/engine/physics/physics_2d.h`)

```cpp
namespace engine::physics {
void StepPhysics2D(engine::ecs::Registry& registry, float dt);
}
```

Executes one physics simulation step of duration `dt` (seconds) in three phases:
1. **Velocity & Gravity Integration**: For every entity with `Transform2DComponent` and `RigidBody2DComponent` where `!rb.is_kinematic`:
   - Applies gravity: `rb.velocity.y -= 400.0f * rb.gravity_scale * dt;`
   - Integrates position: `tf.position.x += rb.velocity.x * dt;` and `tf.position.y += rb.velocity.y * dt;`
2. **Collider Collection**: Gathers world-space AABBs (`position + offset`, `size`) for every entity with `Transform2DComponent` and `BoxCollider2DComponent` where `!bc.is_trigger`.
3. **Solid AABB Resolution**: For each dynamic (`!rb.is_kinematic`), non-trigger (`!bc.is_trigger`) entity with `Transform2DComponent`, `RigidBody2DComponent`, and `BoxCollider2DComponent`, tests against all other collected solid colliders. On overlap (`ox > 0 && oy > 0`), separates the dynamic body along the axis of minimum overlap (`ox < oy` resolves X; otherwise Y) and zeroes velocity along that resolved axis.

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

### D. Spatial Queries & Contact Events (`PHYS-02`)
- **Contact Events**: `StepPhysics2D` tracks active overlapping pairs per `Registry` and emits `"collision_enter"`, `"collision_exit"`, `"trigger_enter"`, and `"trigger_exit"` via `registry.Events().EmitTo(...)` (payload = other `EntityId`). Call `ResetPhysicsContacts(registry)` when resetting a scene in-place.
- **Spatial Queries**:
  - `RaycastHit2D Raycast2D(registry, origin, direction, max_distance, mask, ignore)` (slab intersection returning hit point, surface normal, distance, and entity; also `engine.raycast(...)` in Lua).
  - `OverlapCircle(registry, center, radius, mask)` (also `engine.overlap_circle(...)` in Lua) and `OverlapBox(registry, min_pt, max_pt, mask)`.
- **Validation**: `tests/m13_test.cpp` and `make m13-demo` (see [ADR 0009](../adr/0009-responsive-ui-physics-queries-and-camera2d.md)).

---

## 3. Usage Example

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/physics/physics_2d.h"

engine::ecs::Registry registry;

// Create a dynamic player body affected by gravity
auto player = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    player, engine::math::Vector2{100.0f, 200.0f});
auto& rb = registry.AddComponent<engine::ecs::RigidBody2DComponent>(player);
rb.gravity_scale = 1.0f;
registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
    player, engine::math::Vector2{32.0f, 32.0f});

// Create a static floor collider (no RigidBody2DComponent required)
auto floor = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    floor, engine::math::Vector2{0.0f, 0.0f});
registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
    floor, engine::math::Vector2{800.0f, 32.0f});

// Step physics in the fixed/frame update loop
engine::physics::StepPhysics2D(registry, 1.0f / 60.0f);
```

---

## 4. Invariants, Threading & Memory Ownership

1. **Main-Thread Execution**: `StepPhysics2D` mutates `Transform2DComponent` and `RigidBody2DComponent` pools directly and must be invoked on the simulation thread without concurrent structural edits to the `Registry`.
2. **Contact Pair Cache**: `StepPhysics2D` tracks active overlapping collider pairs per `Registry` to fire edge-triggered `enter`/`exit` entity events. Call `ResetPhysicsContacts(registry)` whenever clearing or resetting a scene in-place without destroying the `Registry`.
3. **Static vs. Dynamic Colliders**: Static geometry only needs `Transform2DComponent` and `BoxCollider2DComponent` (with `is_trigger = false`). Kinematic moving obstacles can add `RigidBody2DComponent` with `is_kinematic = true`.
4. **Coordinate Convention**: Positive Y is upward; gravity applies `-400.0f * gravity_scale * dt` to `velocity.y`.
