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

## 2. Layered Architecture

The engine is structured into five layers. Dependencies flow strictly **downward**; circular dependencies between layers or subsystems are prohibited.

```text
┌────────────────────────────────────────────────────────────────────┐
│                          Downstream Game                           │
│               (Consumes engine::engine CMake alias)                │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                     Application & Scene Layer                      │
│     (engine::core::Application runner, Scene & SceneManager)       │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                      Engine Subsystems Layer                       │
│   ┌───────────────┐  ┌───────────────┐  ┌──────────────────────┐   │
│   │      ECS      │  │   Renderer    │  │       Physics        │   │
│   │ (Registry,    │  │ (Batching,    │  │ (StepPhysics2D,      │   │
│   │  Hierarchy,   │  │  RenderQueue, │  │  Raycast2D, Overlap) │   │
│   │  EntityEvents)│  │  Camera2D,FBO)│  └──────────────────────┘   │
│   └───────────────┘  └───────────────┘                             │
│   ┌───────────────┐  ┌───────────────┐  ┌──────────────────────┐   │
│   │   Scripting   │  │      UI       │  │   Audio & Debug &    │   │
│   │  (Lua 5.4,    │  │ (UIContext,   │  │    Serialization     │   │
│   │  _ENV,Reload) │  │  AnchorRect)  │  │ (SceneSerializer)    │   │
│   └───────────────┘  └───────────────┘  └──────────────────────┘   │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                   Platform & Input Abstraction                     │
│     (Window / GlfwWindow, OpenGL 3.3 Context, Input polling)       │
└─────────────────────────────────┬──────────────────────────────────┘
                                  │
┌─────────────────────────────────▼──────────────────────────────────┐
│                         Core & Math Layer                          │
│  (Math, Log, Assert, Clock/Timestep, Tween, EventBus, AssetManager)│
└────────────────────────────────────────────────────────────────────┘
```

---

## 3. Subsystem Communication Rules

* **Batched & Queue-Sorted Rendering**: Game systems never issue raw OpenGL commands directly. Systems either draw within `PrimitiveRenderer::BeginBatch`/`EndBatch` (with optional `Camera2DSystem::GetViewProjection` and `Material2D` batch-flush switching) or submit Z-layered items into `RenderQueue`, which sorts back-to-front before flushing.
* **Safe ECS Iteration & Deferred Destruction**: Systems iterate over contiguous views (`Registry::GetView<Ts...>().Each(...)`). Entities destroyed inside iteration callbacks are queued with `Registry::QueueDestroy()` and purged safely outside views via `Registry::FlushDestroyed()`. Parent-child destruction cascades post-order and cleans up `EntityEvents` listeners and Lua `_ENV` state automatically.
* **Decoupled Lua Scripting**: Each scripted entity runs inside an isolated `_ENV` sandbox driven by `ScriptSystem::Update(registry, lua, dt)` through standard callbacks (`on_create()` on load/hot-reload and `on_update(dt)` every tick with `entity_id` and `dt` set in `_ENV`), communicating across C++ and Lua via `EventBus::Global()`, `Registry::Events()`, and `engine.*` bridge functions without exposing raw storage pointers.
