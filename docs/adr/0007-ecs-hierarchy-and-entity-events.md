# ADR 0007: ECS Object Trees & Hierarchical Entity Events

* **Status**: Accepted
* **Date**: 2026-12-01
* **Author(s)**: Systems & Documentation Agents
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

As games built on the Agentic Game Engine scale beyond flat entity lists (e.g. ships with turrets and shields, character rigs with attached weapons, nested UI/scene containers), developers need:
1. **Parent-child object trees** with hierarchical 2D transform propagation (local offsets, rotations, and scale inheriting from ancestors).
2. **Deterministic subtree teardown** when a parent entity is destroyed.
3. **Entity-scoped and hierarchical event routing** (direct delivery to one entity, bubbling up to ancestors with consumption, and broadcasting down a subtree with branch pruning) accessible from both C++ and Lua.

Traditional scene graphs solve this with OOP `Node` inheritance (`class Node { Node* parent; std::vector<std::unique_ptr<Node>> children; }`), which breaks ECS `SparseSet<T>` cache locality, introduces per-entity heap allocations, and splits gameplay state across two competing object models.

## Considered Options

* **Option 1: OOP `Node` Scene Graph Inheritance**
  * *Pros*: Familiar to users of Godot/Unity `Transform` trees; direct pointer traversal.
  * *Cons*: Heap-allocates child vectors per node, destroys data-oriented contiguous iteration, duplicates entity lifetime management outside `Registry`, and complicates serialization and generational handle safety.
* **Option 2: `std::vector<EntityId>` Children Inside a `HierarchyComponent`**
  * *Pros*: Keeps hierarchy inside ECS.
  * *Cons*: Every parent entity still allocates a heap `std::vector<EntityId>`, inflating memory fragmentation and making `SparseSet<HierarchyComponent>` non-trivial to relocate.
* **Option 3: Intrusive Doubly-Linked Sibling Component (`HierarchyComponent`) + Split Local/World Transforms + Per-Registry `EntityEvents`**
  * *Pros*: Fixed-size POD `HierarchyComponent` stored contiguously in `SparseSet<HierarchyComponent>` with zero per-entity heap allocations; $O(1)$ attach/detach/unlink; clean separation between gameplay-mutated local `Transform2DComponent` and system-computed `WorldTransform2DComponent`; per-`Registry` `EntityEvents` with automatic cleanup on entity destruction.
  * *Cons*: Sibling iteration follows entity IDs through the `HierarchyComponent` sparse set (extra indirection vs. inline array), and physics bodies must remain root entities until joint/hierarchy-aware physics (`PHYS-02`) is introduced.

## Decision Outcome

Chosen option: **Option 3 — Data-Oriented Intrusive Sibling Links (`HierarchyComponent`), Local/World Transform Split, Post-Order Cascading Destruction, and Per-Registry `EntityEvents`**.

### 1. Intrusive Sibling Links (`HierarchyComponent`)
Parent-child relationships are stored in a fixed-size `HierarchyComponent` (`include/engine/ecs/hierarchy.h`) with six fields:
`parent`, `first_child`, `last_child`, `next_sibling`, `prev_sibling`, and `child_count`.
- Zero per-entity heap allocations; `HierarchyComponent` lives in a standard `SparseSet<HierarchyComponent>`.
- `Hierarchy::SetParent` rejects self-parenting, dead entities, and cycles (`IsDescendantOf`) with no mutation, and optionally preserves world transform (`keep_world_transform = true`) via inverse transform composition.

### 2. Local vs. World Transform Split
- **`Transform2DComponent`** remains the authoritative **local-space** transform mutated by gameplay code and Lua scripts.
- **`WorldTransform2DComponent`** is computed top-down each frame by `TransformHierarchySystem::Update(registry)` (or on demand via `Hierarchy::ComputeWorldTransform(registry, entity)`). Renderers and world-space queries read `WorldTransform2DComponent`.
- **Physics Boundary**: `engine::physics::StepPhysics2D` currently integrates `Transform2DComponent` directly in world space. Dynamic/kinematic physics bodies should remain **root entities** (with visual/sensor children attached beneath them) until hierarchy-aware physics (`PHYS-02`) is implemented.

### 3. Cascading Post-Order Destruction & `OnEntityDestroyed`
- `Registry::DestroyEntity(entity)` unlinks `entity` from its parent and destroys its entire descendant subtree **post-order (deepest children first)** so child teardown hooks can still inspect intact ancestor state before the parent is removed.
- `Registry::OnEntityDestroyed(SignalCallback)` provides a registry-wide hook invoked once per entity prior to component removal. Subsystems such as `LuaState` subscribe to this hook to automatically release per-entity `_ENV` tables and Lua entity event listeners with zero manual bookkeeping.

### 4. Per-Registry `EntityEvents` Alongside `EventBus::Global()`
- **`EventBus::Global()`** (`include/engine/core/event_bus.h`) remains the process-wide pub/sub bus for cross-cutting game-wide topics (e.g. `"level_loaded"`, `"audio_muted"`, `"score_changed"`).
- **`EntityEvents`** (`include/engine/ecs/entity_events.h`), owned per-`Registry` via `registry.Events()`, handles targeted and hierarchical entity messaging:
  - `EmitTo(target, name, payload)` — direct delivery to `target` only.
  - `EmitUp(target, name, payload)` — bubbles `target -> parent -> ... -> root`, halting immediately when any handler sets `event.consumed = true` (or returns truthy in Lua).
  - `EmitDown(root, name, payload)` — pre-order subtree broadcast; setting `event.consumed = true` prunes that node's descendants while sibling branches continue.
- Keeping `EntityEvents` owned by `Registry` ensures multiple registries (e.g. editor preview scenes, unit tests) never cross-talk, and `Registry::DestroyEntity` automatically calls `events_.RemoveEntity(entity)`.

### Consequences

* **Positive**:
  * Preserves `SparseSet<T>` cache locality and avoids per-entity heap allocations for scene trees.
  * Clean, deterministic post-order teardown prevents orphaned children and dangling Lua listeners.
  * Unifies C++ and Lua gameplay around a single ECS tree and event propagation model.
* **Negative**:
  * Gameplay systems that want world positions must call `TransformHierarchySystem::Update(registry)` (or `Hierarchy::ComputeWorldTransform`) before reading `WorldTransform2DComponent`.
  * Physics bodies cannot yet be arbitrarily nested under scaled/rotated parents until `PHYS-02`.
* **Compliance**:
  * Verified by unit tests in `tests/ecs_test.cpp` and `tests/lua_test.cpp`, plus the interactive demo `make hierarchy-demo` (`./build/demos/hierarchy_demo --frames 10`).
