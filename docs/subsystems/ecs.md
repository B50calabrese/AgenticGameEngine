# Entity Component System (ECS)

The **ECS** subsystem (`engine::ecs`) provides a data-oriented, cache-friendly Entity Component System built on contiguous `SparseSet<T>` pools, generational `EntityId`s, lifecycle signals, and a suite of standard gameplay components.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/ecs/` (`entity.h`, `sparse_set.h`, `registry.h`, `components.h`)
* **Tests**: `tests/ecs_test.cpp`

---

## 1. Public API Surface

Public headers live in `include/engine/ecs/`:

| Header | Class / Type | Description |
| :--- | :--- | :--- |
| `entity.h` | `EntityId`, `EntityManager` | 32-bit generational IDs (20-bit index, 12-bit generation) with free-list recycling. |
| `sparse_set.h` | `SparseSet<T>`, `ISparseSet` | Contiguous component storage with $O(1)$ lookup, insertion, and swap-and-pop removal. |
| `registry.h` | `Registry`, `Registry::View<...>` | Central coordinator for entity/component lifecycle, `TryGetComponent`, `OnConstruct`/`OnDestroy` signals, `GetView<Ts...>().Each(...)`, and deferred destruction (`QueueDestroy` / `FlushDestroyed`). |
| `components.h` | Standard Components | Engine-provided components for tags, transforms, sprites/animations, scripts, audio, 2D physics, colliders, and health. |

---

## 2. Registry API Highlights

### Entity Lifecycle & Deferred Destruction
- `EntityId CreateEntity()` / `void DestroyEntity(EntityId entity)`
- `void QueueDestroy(EntityId entity)` / `void FlushDestroyed()` — Safely defers destruction until outside of active `View::Each` iterations.
- `bool IsAlive(EntityId entity) const` / `std::size_t AliveCount() const`

### Component Access & Safe Lookup
- `T& AddComponent<T>(EntityId entity, Args&&... args)` — Emplaces component `T` and fires any registered `OnConstruct<T>` callbacks.
- `void RemoveComponent<T>(EntityId entity)` — Fires any registered `OnDestroy<T>` callbacks before removing `T` from its `SparseSet<T>`.
- `bool HasComponent<T>(EntityId entity) const`
- `T& GetComponent<T>(EntityId entity)` / `const T& GetComponent<T>(EntityId entity) const`
- `T* TryGetComponent<T>(EntityId entity)` / `const T* TryGetComponent<T>(EntityId entity) const` — Safe non-throwing lookup returning a pointer to the component, or `nullptr` if the pool does not exist or the entity does not own `T`.

### Lifecycle Signals (`OnConstruct` & `OnDestroy`)
`Registry` supports per-component-type lifecycle hooks using `Registry::SignalCallback` (`std::function<void(Registry&, EntityId)>`):
- `template <typename T> void OnConstruct(SignalCallback cb)` — Invoked immediately after `AddComponent<T>` emplaces `T` on an entity.
- `template <typename T> void OnDestroy(SignalCallback cb)` — Invoked immediately before `T` is removed, during either `RemoveComponent<T>` or `DestroyEntity` (so callbacks can still inspect the component before removal).

### Multi-Component Views
- `GetView<Ts...>().Each([&](EntityId entity, Ts&... comps) { ... })` — Iterates over the smallest component pool in the tuple for cache-friendly intersection.

---

## 3. Standard Components (`include/engine/ecs/components.h`)

| Component | Fields & Defaults | Role |
| :--- | :--- | :--- |
| `TagComponent` | `std::string tag` | Human-readable entity name used by editor UI and `engine.find_entity(tag)`. |
| `Transform2DComponent` | `Vector2 position{0, 0}`, `Vector2 scale{1, 1}`, `float rotation_radians = 0.0f` | 2D world position, scale, and rotation. |
| `SpriteComponent` | `Vector2 size{32, 32}`, `Color color = Color::White()`, `std::shared_ptr<Texture2D> texture = nullptr`, `SpriteAnimation animation`, `std::unordered_map<std::string, SpriteAnimation> clips`, `std::string current_clip = "idle"` | Visual quad/textured sprite with named animation clips. |
| `ScriptComponent` | `std::string script_path`, `bool initialized = false`, `std::int64_t last_write_time = 0` | Attaches a Lua script file to an entity for `ScriptSystem` execution and hot-reload. |
| `AudioSourceComponent` | `std::string sound_path = "sfx/click.wav"`, `float volume = 1.0f`, `bool loop = false`, `bool play_on_start = false` | Associates a sound effect or music clip with an entity. |
| `RigidBody2DComponent` | `Vector2 velocity{0, 0}`, `float gravity_scale = 0.0f`, `float drag = 0.0f`, `bool is_kinematic = false` | 2D dynamic/kinematic body simulated by `engine::physics::StepPhysics2D`. |
| `BoxCollider2DComponent` | `Vector2 size{32, 32}`, `Vector2 offset{0, 0}`, `bool is_trigger = false` | 2D AABB collider for solid resolution and trigger overlap checks. |
| `HealthComponent` | `float hp = 100.0f`, `float max_hp = 100.0f` | Hit points and maximum health for gameplay entities. |

---

## 4. Usage Example

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"

engine::ecs::Registry registry;

// Register lifecycle signals
registry.OnConstruct<engine::ecs::HealthComponent>(
    [](engine::ecs::Registry& reg, engine::ecs::EntityId e) {
      if (auto* hp = reg.TryGetComponent<engine::ecs::HealthComponent>(e)) {
        hp->hp = hp->max_hp;
      }
    });

registry.OnDestroy<engine::ecs::TagComponent>(
    [](engine::ecs::Registry& reg, engine::ecs::EntityId e) {
      // TagComponent is still readable right before removal
      if (const auto* tag = reg.TryGetComponent<engine::ecs::TagComponent>(e)) {
        (void)tag;
      }
    });

auto player = registry.CreateEntity();
registry.AddComponent<engine::ecs::TagComponent>(player, "Player");
registry.AddComponent<engine::ecs::Transform2DComponent>(
    player, engine::math::Vector2{100.0f, 200.0f});
registry.AddComponent<engine::ecs::RigidBody2DComponent>(
    player, engine::math::Vector2{50.0f, 0.0f});
registry.AddComponent<engine::ecs::HealthComponent>(player, 0.0f, 150.0f);

registry.GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::RigidBody2DComponent>()
    .Each([&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& t,
              engine::ecs::RigidBody2DComponent& rb) {
      t.position.x += rb.velocity.x * dt;
      t.position.y += rb.velocity.y * dt;
    });
```

---

## 5. Invariants & Memory Ownership

1. **Pointer Invalidation**: Component pointers returned by `TryGetComponent` or references from `GetComponent` may be invalidated if the same component pool grows or removes elements via swap-and-pop.
2. **Safe Destruction During Iteration**: Always use `QueueDestroy` inside `View::Each` callbacks and call `FlushDestroyed` after iteration completes.

---

## 6. Demo Validation

```bash
make ecs-demo
./build/demos/ecs_demo --frames 10
```
