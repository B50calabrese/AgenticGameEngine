# Guided Tutorials (`demos/tutorials/`)

These eight progressive tutorials show how to combine **AgenticGameEngine** (`v0.2.0`) subsystems into cleanly structured applications. Every tutorial subclasses `engine::app::Application` (automatic window/OpenGL setup, frame timing, `--frames N` headless support, and RAII teardown) and maps 1:1 to source under `demos/tutorials/`.

---

## Learning Path

| # | Guide & Source | `Makefile` Target | Systems Combined |
| :--- | :--- | :--- | :--- |
| 01 | [01: Hello App, Assets & RenderQueue](01_hello_app.md) (`demos/tutorials/01_hello_app/main.cpp`) | `make tut-01` (`make demo`) | `Application`, `AssetManager`, `Input` Actions, `RenderQueue` Z-sorting, `SpriteAnimation`, `Font` |
| 02 | [02: ECS, Physics2D & Camera2D](02_ecs_physics_camera.md) (`demos/tutorials/02_ecs_physics_camera/main.cpp`) | `make tut-02` | `ecs::Registry`, `StepPhysics2D` layers/masks, trigger `EntityEvents`, `Camera2DSystem` follow/shake, `StatsOverlay` |
| 03 | [03: Hierarchy, Lua `_ENV` & EntityEvents](03_lua_hierarchy_events.md) (`demos/tutorials/03_lua_hierarchy_events/main.cpp`) | `make tut-03` | `Hierarchy` parent-child trees, `TransformHierarchySystem`, Lua 5.4 `_ENV` scripting, `EmitUp`/`EmitDown`, deferred cascade destroy |
| 04 | [04: Tilemap, Greedy Colliders & 2D Lighting](04_tilemap_and_lighting.md) (`demos/tutorials/04_tilemap_and_lighting/main.cpp`) | `make tut-04` | `TilemapComponent`, `TilemapSystem::BakeMergedColliders`, `StepPhysics2D`, `LightRenderer2D` + `PointLight2DComponent` |
| 05 | [05: Virtual Resolution & `UIContext`](05_virtual_res_and_ui.md) (`demos/tutorials/05_virtual_res_and_ui/main.cpp`) | `make tut-05` | `ScaleMode::kFitAspect`, `GetVirtualMousePosition()`, `UIContext`, `ComputeAnchoredRect`, widgets & focus nav |
| 06 | [06: `CompositeSprite` & Spatial `AudioEngine`](06_composite_sprites_audio.md) (`demos/tutorials/06_composite_sprites_audio/main.cpp`) | `make tut-06` | ECS-agnostic `CompositeSprite`, `RigRegistry`, `VisualCatalog`, `AudioEngine::SetListenerPosition` / `ComputeSpatialAudioParams` |
| 07 | [07: `AStarGrid2D` & `SceneSerializer`](07_astar_and_serialization.md) (`demos/tutorials/07_astar_and_serialization/main.cpp`) | `make tut-07` | `BuildAStarGridFromTilemap`, `AStarGrid2D::FindPath`, `SaveState`, `ecs::SceneSerializer` round-trip |
| 08 | [08: `DebugDraw2D` & `DevConsole`](08_debug_draw_and_console.md) (`demos/tutorials/08_debug_draw_and_console/main.cpp`) | `make tut-08` | `DebugDraw2D`, `Raycast2D` (const-safe), `DevConsole::RegisterCommand`, `StatsOverlay` |
_For the production multi-system architecture & CLI workflow guide, see [End-to-End Systems Guide](../guides/end_to_end_systems_guide.md)._

---

## Prerequisites & Conventions

* Build everything once with `make build`, or build and run any tutorial directly (`make tut-01` .. `make tut-08`).
* For automated verification, every tutorial accepts `--frames N` (e.g. `./build/demos/tut_01_hello_app --frames 5`).
* All examples follow the engine's core invariants:
  * Use `engine::ecs::kNullEntity` as the sentinel entity ID.
  * Never include OpenGL/GLFW/Lua headers in game code—`#include "engine/engine.h"` includes all 14 module umbrellas (including `font.h`).
  * Reset GPU resources (`LightRenderer2D::Shutdown()`, `PostProcessor::Shutdown()`, `Texture2D`/`Font` handles) inside `OnShutdown()` before `Application` tears down the OpenGL context.

---

## Where to Go Next

* Explore the **Tech Demos** (`demos/tech/`) for deep-dive sandboxes on `PostProcessor`, `Material2D`/`ParticleSystem`/`AudioEngine`, and `UIContext`/`Raycast2D`.
* Study the **End-to-End Game Demos** (`demos/games/`) and the [Submodule Consumer Guide](../guides/submodule_guide.md) when starting your own repository.
