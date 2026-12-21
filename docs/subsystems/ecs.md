# Entity Component System (ECS)

The **ECS** subsystem (`engine::ecs`) provides a data-oriented, cache-friendly Entity Component System built on contiguous `SparseSet<T>` pools, generational `EntityId`s (`engine::ecs::kNullEntity` as the single null sentinel), intrusive parent-child object trees (`ECS-04`), hierarchical world transform propagation, lifecycle signals, and per-registry `EntityEvents`.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/ecs/` (`entity.h`, `sparse_set.h`, `registry.h`, `components.h`, `hierarchy.h`, `entity_events.h`, `animation_system.h`, `tilemap_component.h`, `render_components.h`)
* **Internal Source**: `src/engine/ecs/` (`hierarchy.cpp`, `entity_events.cpp`, `animation_system.cpp`, `tilemap_component.cpp`)
* **Tests**: `tests/ecs_test.cpp`, `tests/hierarchy_test.cpp`, `tests/tilemap_ecs_test.cpp`, `tests/sprite_sheet_test.cpp`

---

## 1. Public API Surface

Public headers live in `include/engine/ecs/`:

| Header | Class / Type | Description |
| :--- | :--- | :--- |
| `entity.h` | `EntityId`, `kNullEntity`, `EntityManager` | 32-bit generational IDs (20-bit index, 12-bit generation) with free-list recycling. `engine::ecs::kNullEntity` (`UINT32_MAX`) is the canonical null entity constant across the engine. |
| `sparse_set.h` | `SparseSet<T>`, `ISparseSet` | Contiguous component storage with $O(1)$ lookup, insertion, and swap-and-pop removal. |
| `registry.h` | `Registry`, `Registry::View<...>` | Central coordinator for entity/component lifecycle, `TryGetComponent`, `OnConstruct`/`OnDestroy`/`OnEntityDestroyed` signals, cascading `DestroyEntity`, `Events()`, `GetView<Ts...>().Each(...)`, and deferred destruction (`QueueDestroy` / `FlushDestroyed`). |
| `hierarchy.h` | `HierarchyComponent`, `WorldTransform2DComponent`, `Hierarchy`, `TransformHierarchySystem` | Zero-allocation intrusive sibling object trees, cycle-safe reparenting, subtree traversal, and top-down local $\rightarrow$ world 2D transform propagation (`ECS-04`). |
| `entity_events.h` | `EntityEvent`, `EntityEvents` | Per-`Registry` entity-scoped event dispatcher supporting direct delivery (`EmitTo`), ancestor bubbling (`EmitUp`), and subtree broadcast (`EmitDown`). |
| `animation_system.h` | `AnimationSystem` | Drives multi-clip `SpriteComponent` animations, `next_clip` auto-transitions, and `"anim_finished"` `EntityEvents` (`REND-10`). |
| `tilemap_component.h` | `TilemapComponent`, `TilemapSystem` | Attaches a standalone `engine::renderer::tilemap::Tilemap` to an entity's transform (`WorldTransform2DComponent` / `Transform2DComponent`) and syncs baked static `BoxCollider2DComponent` entities (`SyncColliders`, `SyncAllDirtyColliders`, `ClearColliders`, `Render`). |
| `render_components.h` | Render ECS Aliases | Explicit `using` aliases in `engine::ecs` for `Camera2DComponent`, `Camera2DSystem`, `ParticleEmitterComponent`, `ParticleSystem`, and `PointLight2DComponent`. |
| `components.h` | Standard Components | Engine-provided components for tags, local transforms, sprites/animations, scripts, audio, 2D physics, colliders, and health. |

---

## 2. Registry API Highlights

### Entity Lifecycle & Cascading Destruction
- `EntityId CreateEntity()`
- `void DestroyEntity(EntityId entity)` — Unlinks `entity` from any parent, destroys its entire hierarchy subtree **post-order (deepest descendants first)**, removes each entity's `EntityEvents` listeners, fires `OnEntityDestroyed` and per-component `OnDestroy<T>` signals, and recycles the entity ID.
- `void QueueDestroy(EntityId entity)` / `void FlushDestroyed()` — Safely defers destruction until outside of active `View::Each` iterations.
- `bool IsAlive(EntityId entity) const` / `std::size_t AliveCount() const`
- `EntityEvents& Events()` / `const EntityEvents& Events() const` — Accesses the registry's per-entity event dispatcher.

### Component Access & Safe Lookup
- `T& AddComponent<T>(EntityId entity, Args&&... args)` — Emplaces component `T` and fires any registered `OnConstruct<T>` callbacks.
- `void RemoveComponent<T>(EntityId entity)` — Fires any registered `OnDestroy<T>` callbacks before removing `T` from its `SparseSet<T>`.
- `bool HasComponent<T>(EntityId entity) const`
- `T& GetComponent<T>(EntityId entity)` / `const T& GetComponent<T>(EntityId entity) const`
- `T* TryGetComponent<T>(EntityId entity)` / `const T* TryGetComponent<T>(EntityId entity) const` — Safe non-throwing lookup returning a pointer to the component, or `nullptr` if the pool does not exist or the entity does not own `T`.

### Lifecycle Signals (`OnConstruct`, `OnDestroy`, `OnEntityDestroyed`)
`Registry` supports lifecycle hooks using `Registry::SignalCallback` (`std::function<void(Registry&, EntityId)>`):
- `template <typename T> void OnConstruct(SignalCallback cb)` — Invoked immediately after `AddComponent<T>` emplaces `T` on an entity.
- `template <typename T> void OnDestroy(SignalCallback cb)` — Invoked immediately before `T` is removed, during either `RemoveComponent<T>` or `DestroyEntity` (so callbacks can still inspect the component before removal).
- `void OnEntityDestroyed(SignalCallback cb)` — Invoked once whenever any entity is destroyed, prior to component removal. Used by subsystems such as `LuaState` to automatically release per-entity `_ENV` tables and Lua event listeners.

### Multi-Component Views
- `GetView<Ts...>().Each([&](EntityId entity, Ts&... comps) { ... })` — Iterates over the smallest component pool in the tuple for cache-friendly intersection.

---

## 3. Object Trees & Hierarchical Transforms (`ECS-04`)

### A. `HierarchyComponent` & `WorldTransform2DComponent` (`include/engine/ecs/hierarchy.h`)
- **`HierarchyComponent`**: Intrusive doubly-linked sibling tree stored contiguously in a `SparseSet` with zero per-entity heap allocations:
  - `EntityId parent = kNullEntity`
  - `EntityId first_child = kNullEntity`, `EntityId last_child = kNullEntity`
  - `EntityId next_sibling = kNullEntity`, `EntityId prev_sibling = kNullEntity`
  - `std::uint32_t child_count = 0`
- **`WorldTransform2DComponent`**: `{ Vector2 position{0, 0}; Vector2 scale{1, 1}; float rotation_radians = 0.0f; }`. Gameplay code mutates local `Transform2DComponent`, while renderers and world-space queries read `WorldTransform2DComponent` computed by `TransformHierarchySystem::Update(registry)`.

### B. `Hierarchy` Static Operations
| Method | Signature | Description |
| :--- | :--- | :--- |
| `SetParent` | `bool SetParent(Registry& registry, EntityId child, EntityId parent, bool keep_world_transform = false)` | Attaches `child` under `parent`. Rejects dead entities, self-parenting, and cycles, returning `false` with no mutation. If `keep_world_transform` is `true`, recalculates `child`'s local `Transform2DComponent` to preserve world pose. |
| `ClearParent` | `void ClearParent(Registry& registry, EntityId child, bool keep_world_transform = false)` | Detaches `child` from its parent so it becomes a root entity. |
| `GetParent` | `EntityId GetParent(const Registry& registry, EntityId entity)` | Returns `entity`'s parent, or `kNullEntity` if root. |
| `GetRoot` | `EntityId GetRoot(const Registry& registry, EntityId entity)` | Walks ancestor links to return the root entity of `entity`'s tree. |
| `GetChildren` | `std::vector<EntityId> GetChildren(const Registry& registry, EntityId entity)` | Returns ordered direct children of `entity`. |
| `IsDescendantOf` | `bool IsDescendantOf(const Registry& registry, EntityId entity, EntityId ancestor)` | Returns `true` if `ancestor` lies on `entity`'s parent chain. |
| `VisitSubtree` | `template <typename Fn> void VisitSubtree(const Registry& registry, EntityId root, Fn&& fn)` | Pre-order DFS starting at `root`. Returning `false` from `fn(EntityId)` skips that node's descendants. |
| `ComputeWorldTransform` | `WorldTransform2DComponent ComputeWorldTransform(const Registry& registry, EntityId entity)` | Computes `entity`'s world transform on demand by walking up to its root. |

### C. `TransformHierarchySystem`
- `TransformHierarchySystem::Update(Registry& registry)` — Traverses all root entities top-down (including pure grouping roots that have `HierarchyComponent` without `Transform2DComponent`), composing parent world transforms with child local `Transform2DComponent` values into `WorldTransform2DComponent`.

---

## 4. Per-Registry Entity Events (`include/engine/ecs/entity_events.h`)

`EntityEvents` (`registry.Events()`) routes targeted and hierarchical signals between entities in the same `Registry`, complementing the process-wide `engine::core::EventBus::Global()`.

- **`EntityEvent`**: `{ std::string name; std::string payload; EntityId target; EntityId current; bool consumed = false; }`.
- **`EntityEvents::Handler`**: `std::function<void(EntityEvent&)>`.

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Subscribe` | `ListenerId Subscribe(EntityId entity, const std::string& name, Handler handler)` | Subscribes `handler` to `name` events targeting or traversing `entity`. Automatically cleaned up on `DestroyEntity`. |
| `Unsubscribe` | `void Unsubscribe(ListenerId id)` | Removes a listener by handle. |
| `EmitTo` | `bool EmitTo(EntityId target, const std::string& name, const std::string& payload = "")` | Delivers directly to `target` only (no hierarchy traversal). Returns `true` if consumed. |
| `EmitUp` | `bool EmitUp(EntityId target, const std::string& name, const std::string& payload = "")` | Bubbles `target -> parent -> ... -> root`, halting immediately if a handler sets `event.consumed = true`. Returns `true` if consumed. |
| `EmitDown` | `bool EmitDown(EntityId root, const std::string& name, const std::string& payload = "")` | Pre-order broadcast down `root`'s subtree. Setting `event.consumed = true` prunes that node's descendants while sibling branches continue. Returns `true` if at least one handler consumed the event. |
| `ListenerCount` | `std::size_t ListenerCount(EntityId entity, const std::string& name) const` | Returns active listener count for `(entity, name)`. |
| `TotalListenerCount` | `std::size_t TotalListenerCount() const` | Returns total active entity event listeners across the registry. |

---

## 5. Sprite Animation System (`REND-10`, `include/engine/ecs/animation_system.h`)

`AnimationSystem` drives named multi-row `SpriteComponent` clip playback and integrates completion directly with `Registry::Events()`:

| Method | Signature | Description |
| :--- | :--- | :--- |
| `PlayClip` | `static bool PlayClip(Registry& registry, EntityId entity, const std::string& clip_name, bool force_restart = false)` | Switches `entity` to `clip_name` inside `SpriteComponent::clips` (restarting from frame 0 if `force_restart` is `true` or the clip changed). Returns `true` if found and activated. |
| `GetCurrentClip` | `static std::string GetCurrentClip(const Registry& registry, EntityId entity)` | Returns the active clip name on `entity` (or `""` if none). |
| `Update` | `static void Update(Registry& registry, float dt)` | Advances all `SpriteComponent` animations by `dt`. Emits `"anim_frame"` on `registry.Events()` for frame-triggered events, and on non-looping clip completion emits `"anim_finished"` (payload = finished clip name) and switches to `next_clip` if configured. |

---

## 6. Standard Components (`include/engine/ecs/components.h`)

| Component | Fields & Defaults | Role |
| :--- | :--- | :--- |
| `TagComponent` | `std::string tag` | Human-readable entity name used by editor UI, `SceneSerializer`, and `engine.find_entity(tag)`. |
| `Transform2DComponent` | `Vector2 position{0, 0}`, `Vector2 scale{1, 1}`, `float rotation_radians = 0.0f` | 2D local position, scale, and rotation (world-space when root). |
| `SpriteComponent` | `Vector2 size{32, 32}`, `Color color = Color::White()`, `std::shared_ptr<Texture2D> texture = nullptr`, `SpriteAnimation animation`, `std::unordered_map<std::string, SpriteAnimation> clips`, `std::string current_clip = "idle"`, `bool flip_x = false`, `bool flip_y = false`, `Vector2 pivot{0.5f, 0.5f}` | Visual quad/textured sprite with named animation clips, axis flipping, and normalized pivot. |
| `ScriptComponent` | `std::string script_path`, `bool initialized = false`, `std::int64_t last_write_time = 0` | Attaches a Lua script file to an entity for `ScriptSystem` execution and hot-reload. |
| `AudioSourceComponent` | `std::string sound_path = "sfx/click.wav"`, `float volume = 1.0f`, `bool loop = false`, `bool play_on_start = false` | Associates a sound effect or music clip with an entity. |
| `RigidBody2DComponent` | `Vector2 velocity{0, 0}`, `float gravity_scale = 0.0f`, `float drag = 0.0f`, `bool is_kinematic = false` | 2D dynamic/kinematic body simulated by `engine::physics::StepPhysics2D`. |
| `BoxCollider2DComponent` | `Vector2 size{32, 32}`, `Vector2 offset{0, 0}`, `bool is_trigger = false`, `std::uint32_t layer = 0x00000001u`, `std::uint32_t mask = 0xFFFFFFFFu` | 2D AABB collider with layer/mask filtering for solid resolution and trigger overlap checks. |
| `HealthComponent` | `float hp = 100.0f`, `float max_hp = 100.0f` | Hit points and maximum health for gameplay entities. |

---

## 7. Usage Example

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"

engine::ecs::Registry registry;

auto ship = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    ship, engine::math::Vector2{400.0f, 300.0f});

auto turret = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(
    turret, engine::math::Vector2{32.0f, 0.0f});
engine::ecs::Hierarchy::SetParent(registry, turret, ship);

// Propagate local -> world transforms
engine::ecs::TransformHierarchySystem::Update(registry);

// Subscribe to a bubbling event on the parent ship
registry.Events().Subscribe(ship, "damage", [](engine::ecs::EntityEvent& ev) {
  ev.consumed = true;  // Halt bubbling above the ship
});

// Emit from child turret -> bubbles up to ship
registry.Events().EmitUp(turret, "damage", "15");
```

---

## 8. Invariants & Memory Ownership

1. **Pointer Invalidation**: Component pointers returned by `TryGetComponent` or references from `GetComponent` may be invalidated if the same component pool grows or removes elements via swap-and-pop.
2. **Safe Destruction During Iteration**: Always use `QueueDestroy` inside `View::Each` callbacks and call `FlushDestroyed` after iteration completes.
3. **Physics Root Constraint**: `StepPhysics2D` reads and mutates local `Transform2DComponent` directly, so keep dynamic/kinematic `RigidBody2DComponent` entities as hierarchy roots (with visual/sensor children attached below them).

---

## 9. Demo Validation & Related ADRs

```bash
make tut-02
./build/demos/tut_02_ecs_physics_camera --frames 10

make tut-03
./build/demos/tut_03_lua_hierarchy_events --frames 10

make tech-visuals
./build/demos/tech_visuals_audio --frames 10
```

## v0.2.0 Sub-Packages, Const Views & Split Components

* **Focused Component Headers (`components.h` umbrella)**:
  * `transform_components.h` (`Transform2DComponent`)
  * `sprite_component.h` (`SpriteComponent`)
  * `physics_components.h` (`RigidBody2DComponent`, `BoxCollider2DComponent`, `CircleCollider2DComponent`)
  * `gameplay_components.h` (`TagComponent`, `ScriptComponent`, `AudioSourceComponent`, `HealthComponent`)
* **Layer 2 Systems Moved Into `include/engine/ecs/`**:
  * `camera_2d_system.h` (`Camera2DComponent`, `CameraBounds2D`, `Camera2DSystem`)
  * `lighting_2d_system.h` (`PointLight2DComponent`, `CollectLights`, `Lighting2DSystem`)
  * `particle_system.h` (`ParticleEmitterComponent`, `ParticleSystem`)
  * `scene_serializer.h` (`SceneSerializer` — split into `scene_serializer.cpp` + `scene_serializer_read.cpp`)
* **Const-Correctness & Lifetime Safety**:
  * `Registry::ConstView<Ts...>` and `Registry::GetView<Ts...>() const` allow read-only physics/debug queries without `const_cast`.
  * `Registry::LifetimeHandle()` provides a `std::shared_ptr<Registry*>` token for safe `std::weak_ptr` external caches (used by `physics_2d.cpp`).

* **Related ADRs**: [ADR 0007 - ECS Object Trees & Hierarchical Entity Events](../adr/0007-ecs-hierarchy-and-entity-events.md), [ADR 0008 - Sparse-Set ECS Architecture](../adr/0008-sparse-set-ecs-architecture.md), [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md), [ADR 0015 - Header Naming & ECS Wrapper Boundaries](../adr/0015-header-naming-and-ecs-wrapper-boundaries.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
