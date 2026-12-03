# ADR 0008: Sparse-Set ECS Architecture & Generational Entities

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems Agent
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

Gameplay subsystems in **AgenticGameEngine** (rendering, 2D physics, Lua scripting, audio, and the Dear ImGui editor) need to create, query, iterate, and destroy thousands of 2D game entities without pointer-chasing heap overhead, dangling entity references, or rigid OOP inheritance hierarchies. Because the engine is consumed as a `git submodule` (`engine::engine`), the ECS must also remain header-clean, C++17 standard-library-based, and free of external ECS dependencies in public headers.

## Considered Options

* **Option 1: Polymorphic `GameObject` / `Component` Heap Hierarchy**
  * *Pros*: Familiar OOP mental model; trivial per-object virtual `Update()` dispatch.
  * *Cons*: Scattered heap allocations (`std::vector<std::unique_ptr<Component>>`), poor CPU cache locality in frame loops, virtual call overhead, and fragile cross-entity raw pointers.
* **Option 2: Archetype / Table-Based ECS**
  * *Pros*: Optimal linear iteration when multiple components always co-occur in identical combinations.
  * *Cons*: Adding or removing a single component (e.g., attaching a temporary status or `HierarchyComponent`) moves all of an entity's components across archetype tables, complicating implementation and dynamic gameplay mutations.
* **Option 3: Generational 32-Bit `EntityId` + Type-Erased `SparseSet<T>` Pools + Smallest-Pool `Registry::View`**
  * *Pros*: Contiguous `std::vector<T>` component storage per component type; $O(1)$ component lookup, insertion, and swap-and-pop removal without moving unrelated components; safe stale-handle detection via generational bits; compact zero-dependency C++17 implementation.
  * *Cons*: Multi-component `View<Ts...>` performs sparse-array probes on secondary pools rather than lockstep archetype iteration, and `GetComponent` references can be invalidated when the same pool reallocates or swap-pops.

## Decision Outcome

Chosen option: **Option 3 — Generational 32-Bit `EntityId` (`entity.h`), Contiguous `SparseSet<T>` Pools (`sparse_set.h`), and Central `Registry` Coordinator (`registry.h`)**.

### Key Architectural Invariants

1. **Packed 32-Bit Generational `EntityId` (`include/engine/ecs/entity.h`)**:
   * Lower 20 bits (`kEntityIndexBits = 20`, up to ~1M concurrent entities) store the slot index; upper 12 bits (`kEntityGenMask = 0xFFFu`, 4,096 generations per slot) store the generation counter; `kNullEntity` is `UINT32_MAX`.
   * `EntityManager` recycles destroyed indices via `free_indices_` and increments `generations_[index]`, ensuring stale `EntityId` handles fail `IsAlive(id)` and `SparseSet::Has(id)` checks in $O(1)$ time.
2. **Contiguous `SparseSet<T>` Storage (`include/engine/ecs/sparse_set.h`)**:
   * Maps entity slot index via `sparse_` to packed `dense_entities_` and `dense_data_` vectors.
   * `Remove(entity)` swaps the last dense element into the removed slot and updates the moved entity's `sparse_` entry, preserving contiguous `dense_data_` with zero holes.
   * `Has(entity)` verifies both `sparse_[index] != kInvalidDense` and `dense_entities_[dense_idx] == entity` (full generational ID match).
3. **`Registry`, Smallest-Pool `View`, Lifecycle Signals, and Deferred Destruction (`include/engine/ecs/registry.h`)**:
   * `Registry` owns pools via `std::unordered_map<std::type_index, std::unique_ptr<ISparseSet>>` and exposes non-throwing `TryGetComponent<T>` alongside `GetComponent<T>`.
   * `GetView<Ts...>().Each(...)` selects the smallest `SparseSet` among `Ts...` as the driver array and intersects remaining pools via `Has(entity)`.
   * Structural destruction inside `View::Each` loops uses `QueueDestroy(entity)` followed by `FlushDestroyed()` (which swaps `destroy_queue_` locally so callbacks triggered during teardown remain re-entrant-safe).
   * `OnConstruct<T>`, `OnDestroy<T>` (fired before component removal), `OnEntityDestroyed`, and `LifetimeHandle()` allow subsystems (`LuaState`, `Hierarchy`, `EntityEvents` — see [ADR 0007](0007-ecs-hierarchy-and-entity-events.md)) to hook entity lifecycles cleanly without coupling `Registry` to scripting or rendering.

### Consequences

* **Positive**:
  * Cache-friendly contiguous `std::vector<T>` storage for standard POD/value components (`include/engine/ecs/components.h`) with $O(1)$ add/remove/lookup.
  * Zero external library leakage in `include/engine/ecs/`.
  * Generational handles eliminate use-after-free entity bugs across Lua scripts, events, and deferred destruction queues.
* **Negative**:
  * Pointers/references into a `SparseSet<T>` (`GetComponent` / `TryGetComponent`) must not be cached across operations that insert into or remove from that same `SparseSet<T>`.
  * `sparse_` vectors grow proportionally to the highest simultaneous entity index allocated in a `Registry`.
* **Compliance**:
  * Verified by `tests/ecs_test.cpp` (`EntityManagerTest`, `SparseSetTest`, `RegistryTest`) and `tests/hierarchy_test.cpp`.
