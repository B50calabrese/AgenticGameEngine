# Architecture Overview

This page describes the high-level architecture, subsystem topology, and layering of the **Agentic Game Engine**.

---

## 1. Design Philosophy

1. **Submodule-First (Consumer Isolation)**:
   The engine is architected to be embedded as a git submodule inside downstream game repositories. The public API lives exclusively under `include/engine/` and never exposes private internal headers, vendor headers (`glfw3.h`, `glad.h`, `lua.h`, `miniaudio.h`, `imgui.h`), or low-level graphics handles.
2. **2D Focus with Multi-Dimensional Generalization**:
   The engine's primary focus is fast 2D gameplay (sprites, batching, 2D physics/spatial queries, tilemaps, particles, anchored UI), while foundational primitives (`Vector3`, `Vector4`, `Matrix4`, `Transform`, `RenderQueue`) are structured to generalize cleanly to 2.5D and 3D.
3. **Data-Oriented & Cache-Friendly**:
   Hot loops (ECS iteration over `SparseSet<T>` pools, physics integration, particle pools, render batch generation) operate over contiguous memory buffers without per-frame heap allocations.

---

## 2. Layered Architecture (4-Layer Acyclic DAG)

Dependencies flow strictly **downward** across four enforced layers (`scripts/check_architecture.py`). Reverse-layer includes are hard-failed in CI:

```text
┌────────────────────────────────────────────────────────────────────┐
│                   Layer 3: Application Runner                      │
│          app/ (engine::app::Application, SceneManager host)        │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                 Layer 2: ECS & World Systems                       │
│  ecs/ (Registry, Hierarchy, EntityEvents, split components,        │
│        Camera2DSystem, Lighting2DSystem, ParticleSystem,           │
│        TilemapComponent, CompositeSpriteComponent, SceneSerializer)│
│  physics/ (StepPhysics2D, Raycast2D, Overlap*)                     │
│  scripting/ (LuaState, ScriptSystem)                               │
│  debug/ (DebugDraw2D, DevConsole, StatsOverlay)                    │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│          Layer 1: Standalone Subsystems (Zero ECS Deps)            │
│  input/ (Input, actions, gamepads)    audio/ (miniaudio mixer)     │
│  assets/ (AssetManager cache)         ui/ (UIContext, Rect)        │
│  serialization/ (SaveState, ProjectManifest)                       │
│  renderer/{hal, draw2d, effects, sprites, tilemap, render25d}/     │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                      Layer 0: Foundation                           │
│  core/ (Log, Assert, Clock, Timestep, Timer, Easing, EventBus,     │
│         Scene, Version)                                            │
│  math/ (Vector2/3/4, Matrix4, Transform, AStarGrid2D, Random, Hash)│
│  platform/ (Abstract Window, GLFW backend)                         │
└────────────────────────────────────────────────────────────────────┘
```

* Module umbrella headers live at `include/engine/<module>.h`; `include/engine/engine.h` includes all 14 module umbrellas in DAG order.
* Opt-in 2.5D extension umbrella `include/engine/render25d.h` exposes `engine::renderer::render25d` (`Camera3D`, `StaticMesh3D`, `BillboardRenderer`, `ComputeBillboardCorners`) without altering 2D defaults.
* See [ADR 0019](../adr/0019-repo-wide-package-layering-versioning-and-governance.md) for nested namespace rules and the `0.2.x` deprecation window.

---

## 3. Subsystem Communication Rules

* **Batched & Queue-Sorted Rendering**: Game systems never issue raw OpenGL commands directly. Systems either draw within `PrimitiveRenderer::BeginBatch`/`EndBatch` (with optional `Camera2DSystem::GetViewProjection` and `Material2D` batch-flush switching) or submit Z-layered items into `RenderQueue`, which sorts back-to-front before flushing.
* **Safe ECS Iteration & Deferred Destruction**: Systems iterate over contiguous views (`Registry::GetView<Ts...>().Each(...)`). Entities destroyed inside iteration callbacks are queued with `Registry::QueueDestroy()` and purged safely outside views via `Registry::FlushDestroyed()`. Parent-child destruction cascades post-order and cleans up `EntityEvents` listeners and Lua `_ENV` state automatically.
* **Decoupled Lua Scripting**: Each scripted entity runs inside an isolated `_ENV` sandbox driven by `ScriptSystem::Update(registry, lua, dt)` through standard callbacks (`on_create()` on load/hot-reload and `on_update(dt)` every tick with `entity_id` and `dt` set in `_ENV`), communicating across C++ and Lua via `EventBus::Global()`, `Registry::Events()`, and `engine.*` bridge functions without exposing raw storage pointers.
* **Fixed-Timestep Loop & Scene Lifecycle**: `engine::app::Application` runs `FixedTimestepAccumulator` (`OnFixedUpdate(fixed_dt)`) with hitch clamping (`max_frame_dt`) and step capping (`max_fixed_steps_per_frame`) before variable-step `OnUpdate(dt)` and `OnRender(width, height)`. Attached or owned `SceneManager` instances automatically participate in `FixedUpdate`, `Update`, `Render`, and GL-safe pre-window `Shutdown()`.
* **Standalone Value Types vs. Optional ECS Wrappers**: Core data and helper algorithms (`engine::renderer::tilemap::Tilemap`, `BakeTilemapColliders`, `Tileset`/`TilesetLoader`, `SpriteAnimation`, `SaveState`, `ComputeAnchoredRect`) have zero dependency on `engine::ecs::Registry`. ECS components and systems (`engine::ecs::TilemapComponent`/`TilemapSystem`, `SpriteComponent`/`AnimationSystem`, `SceneSerializer`) build strictly on top of those standalone primitives (see [ADR 0015](../adr/0015-header-naming-and-ecs-wrapper-boundaries.md)).
* **Coordinate Conventions**: World space, tilemaps, `UIContext`, and OpenGL textures loaded via `stbi_set_flip_vertically_on_load(1)` use bottom-left Y-up coordinates (`ComputeAnchoredRect`, `Camera2DSystem::ScreenToWorld`, `Tilemap::WorldToTile`). Raw window mouse input is top-left Y-down; use `Input::GetMousePositionBottomLeft(viewport_height)` before UI hit-testing or camera unprojection. See [Coordinates & Usage Patterns](../guides/coordinates_and_patterns.md).
