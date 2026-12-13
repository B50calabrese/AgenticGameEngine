# Guided Tutorials (`demos/tutorials/`)

These four progressive tutorials show how to combine **AgenticGameEngine** subsystems into cleanly structured applications. Every tutorial subclasses `engine::core::Application` (automatic window/OpenGL setup, frame timing, `--frames N` headless support, and RAII teardown) and maps 1:1 to source under `demos/tutorials/`.

---

## Learning Path

| # | Guide & Source | `Makefile` Target | Systems Combined |
| :--- | :--- | :--- | :--- |
| 01 | [01: Hello App, Assets & RenderQueue](01_hello_app.md) (`demos/tutorials/01_hello_app/main.cpp`) | `make tut-01` (`make demo`) | `Application`, `AssetManager`, `Input` Actions, `RenderQueue` Z-sorting, `SpriteAnimation`, `Font` |
| 02 | [02: ECS, Physics2D & Camera2D](02_ecs_physics_camera.md) (`demos/tutorials/02_ecs_physics_camera/main.cpp`) | `make tut-02` | `ecs::Registry`, `StepPhysics2D` layers/masks, trigger `EntityEvents`, `Camera2DSystem` follow/shake, `StatsOverlay` |
| 03 | [03: Hierarchy, Lua `_ENV` & EntityEvents](03_lua_hierarchy_events.md) (`demos/tutorials/03_lua_hierarchy_events/main.cpp`) | `make tut-03` | `Hierarchy` parent-child trees, `TransformHierarchySystem`, Lua 5.4 `_ENV` scripting, `EmitUp`/`EmitDown`, deferred cascade destroy |
| 04 | [04: Tilemap, Greedy Colliders & 2D Lighting](04_tilemap_and_lighting.md) (`demos/tutorials/04_tilemap_and_lighting/main.cpp`) | `make tut-04` | `TilemapComponent`, `TilemapSystem::BakeMergedColliders`, `StepPhysics2D`, `LightRenderer2D` + `PointLight2DComponent` |
| 05 | [05: End-to-End Production Systems Guide](05_end_to_end_systems.md) | `make tech-sprites-tilemaps` | Fixed-step `Application` + `SceneManager`, `SpriteFrame` + `AnimationSystem`, Multi-layer `Tilemap` + `SyncAllDirtyColliders`, `LightRenderer2D` + `PostProcessor`, Lua hot-reload, `SceneSerializer`, `age_cli` |

---

## Prerequisites & Conventions

* Build everything once with `make build`, or build and run any tutorial directly (`make tut-01` .. `make tut-04`).
* For automated verification, every tutorial accepts `--frames N` (e.g. `./build/demos/tut_01_hello_app --frames 5`).
* All examples follow the engine's core invariants:
  * Use `engine::ecs::kNullEntity` as the sentinel entity ID.
  * Never include OpenGL/GLFW/Lua headers in game code—`#include "engine/engine.h"` (plus optional `"engine/renderer/font.h"`) covers everything.
  * Reset GPU resources (`LightRenderer2D::Shutdown()`, `PostProcessor::Shutdown()`, `Texture2D`/`Font` handles) inside `OnShutdown()` before `Application` tears down the OpenGL context.

---

## Where to Go Next

* Explore the **Tech Demos** (`demos/tech/`) for deep-dive sandboxes on `PostProcessor`, `Material2D`/`ParticleSystem`/`AudioEngine`, and `UIContext`/`Raycast2D`.
* Study the **End-to-End Game Demos** (`demos/games/`) and the [Submodule Consumer Guide](../guides/submodule_guide.md) when starting your own repository.
