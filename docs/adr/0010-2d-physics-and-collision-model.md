# ADR 0010: Lightweight Stateless 2D AABB Physics & Kinematics Model

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems Agent
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

2D arcade, platformer, and top-down action games built on **AgenticGameEngine** need responsive velocity/gravity integration, solid wall/floor collision resolution, kinematic obstacles, and non-blocking trigger volumes integrated directly with ECS `Transform2DComponent` data. Introducing a full rigid-body solver early would require synchronizing duplicate transform/body worlds, tuning rotational inertia/constraints undesirable in crisp 2D pixel/arcade games, and adding another third-party build dependency.

## Considered Options

* **Option 1: Embed a Full 2D Rigid-Body Solver (e.g., Box2D)**
  * *Pros*: Continuous collision detection (CCD), rotational impulses, polygon/circle shapes, joints, and spatial broadphase out of the box.
  * *Cons*: Requires maintaining parallel Box2D bodies alongside ECS components, complicates direct Lua/editor position teleports, and adds non-arcade rotational physics overhead when simple axis-aligned collision suffices.
* **Option 2: Ad-Hoc Per-Demo Collision Checks Only**
  * *Pros*: Zero engine code.
  * *Cons*: Duplicates gravity and AABB push-out math across demos, `age_runtime`, and editor play-mode.
* **Option 3: Stateless ECS `StepPhysics2D` System over `Transform2DComponent`, `RigidBody2DComponent`, and `BoxCollider2DComponent`**
  * *Pros*: Zero persistent physics world state; reads and mutates ECS component pools directly; crisp, predictable minimum-penetration-axis AABB slide behavior; zero external dependencies.
  * *Cons*: Axis-aligned boxes only, discrete timestep integration (can tunnel at huge `dt` if unclamped), and $O(N \times M)$ broadphase until spatial partitioning and collision layers (`PHYS-02`) are added.

## Decision Outcome

Chosen option: **Option 3 — Stateless 3-Phase ECS AABB Solver (`engine::physics::StepPhysics2D`)**.

### Key Architectural Invariants

1. **ECS-Native Data Model (`include/engine/ecs/components.h`)**:
   * **`RigidBody2DComponent`**: `velocity` (`Vector2`), `gravity_scale` (`float`, scaling base downward acceleration `-400.0f` units/s² along +Y-up), `drag` (`float`, reserved for linear damping), and `is_kinematic` (`bool`).
   * **`BoxCollider2DComponent`**: axis-aligned `size` (`Vector2`), local `offset` (`Vector2` added to `Transform2DComponent::position`), and `is_trigger` (`bool`).
   * Static world geometry requires only `Transform2DComponent` + `BoxCollider2DComponent` (`is_trigger = false`) with no `RigidBody2DComponent`.
2. **Three-Phase Step (`include/engine/physics/physics_2d.h`, `src/engine/physics/physics_2d.cpp`)**:
   * Negative timesteps (`dt < 0.0f`) return immediately as a safe no-op.
   * **Phase 1 (Semi-Implicit Euler Integration)**: For every non-kinematic `(Transform2DComponent, RigidBody2DComponent)` entity, updates `velocity.y -= 400.0f * gravity_scale * dt` and advances `position += velocity * dt`.
   * **Phase 2 (Solid Collider Collection)**: Collects entity IDs, offsets, and sizes for all non-trigger `(Transform2DComponent, BoxCollider2DComponent)` entities.
   * **Phase 3 (Minimum-Axis AABB Resolution)**: Each dynamic (`!is_kinematic`), non-trigger entity resolves overlaps (`ox > 0.0f && oy > 0.0f`) against other solid colliders by reading live `Transform2DComponent` positions (preventing double-separation on dynamic-vs-dynamic pairs), pushing out along `X` when `ox < oy` or `Y` otherwise, and zeroing the blocked velocity component while preserving perpendicular slide velocity.
3. **Trigger & Hierarchy Boundaries**:
   * Colliders with `is_trigger = true` are skipped by solid resolution in `StepPhysics2D` while remaining queryable for gameplay overlap tests (e.g., `engine.is_colliding(a, b)` in Lua).
   * Because `StepPhysics2D` mutates `Transform2DComponent` directly as world-space coordinates, physics bodies must remain root entities in ECS hierarchies (see [ADR 0007](0007-ecs-hierarchy-and-entity-events.md)) until `PHYS-02`.

### Consequences

* **Positive**:
  * Editor gizmos, scene serialization, Lua scripts (`engine.set_position`, `engine.set_velocity`), and `StepPhysics2D` share the exact same ECS components with zero synchronization glue.
  * Deterministic, arcade-friendly wall sliding and floor landing out of the box.
* **Negative**:
  * Callers should clamp frame `dt` (e.g., `<= 0.033f` as in `demos/runtime/main.cpp`) to avoid discrete-step tunneling through thin colliders.
  * Collision layers/masks, `on_collision_enter`/`exit` callbacks, `Raycast2D`, damping via `drag`, and spatial broadphase are deferred to `PHYS-02`.
* **Compliance**:
  * Verified by `tests/physics_test.cpp` (kinematics, gravity scales, kinematic bodies, edge contact, X/Y minimum-axis slide, offsets, triggers, dynamic-vs-dynamic single separation, zero/negative `dt`, and degenerate collider sizes).
