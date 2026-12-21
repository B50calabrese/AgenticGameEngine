# API Decision Matrix ("Which System Do I Use?")

Quick guide for choosing the right **AgenticGameEngine** (`v0.2.0`) API for common game tasks.

| Task | Use This | Namespace / Header | When to Use the Alternative |
| :--- | :--- | :--- | :--- |
| **Draw a few quads/circles/lines immediately** | `PrimitiveRenderer` | `engine::renderer::draw2d` (`primitive_renderer.h`) | Use `RenderQueue` when items arrive from multiple systems or need `(layer, z_index)` sorting across blend modes and materials. |
| **Depth-sorted / multi-layer world rendering** | `RenderQueue` | `engine::renderer::draw2d` (`render_queue.h`) | Use `PrimitiveRenderer` directly for HUD overlays or single-pass background/lightmap quads. |
| **Custom shader, hit-flash, UV scroll, sway** | `Material2D` | `engine::renderer::draw2d` (`material.h`) | Stick to the default batch material when drawing plain tinted or textured sprites (fewer draw flushes). |
| **Simple single-texture / animated sprite** | `SpriteComponent` + `AnimationSystem` | `engine::ecs` (`sprite_component.h`, `animation_system.h`) | Use `TextureAtlas` + `DrawRegion` for standalone non-ECS sprites. |
| **Layered paper-doll character with equipment & sockets** | `CompositeSprite`, `RigRegistry`, `VisualCatalog` | `engine::renderer::sprites` (`composite_sprite*.h`) | Use optional `engine::ecs::CompositeSpriteComponent` / `CompositeSpriteSystem` if you want ECS ownership. |
| **Tile grid without ECS** | `Tilemap` + `RenderTilemap` + `BakeTilemapColliders` | `engine::renderer::tilemap` (`tilemap.h`) | Use `engine::ecs::TilemapComponent` + `TilemapSystem` when colliders/transforms are managed inside a `Registry`. |
| **Rigid bodies, gravity, trigger/solid callbacks** | `StepPhysics2D` | `engine::physics` (`physics_2d.h`) | Use `Raycast2D`, `OverlapCircle`, or `OverlapBox` for instant line-of-sight, melee hitboxes, or ground probes. |
| **Grid pathfinding / enemy navigation** | `AStarGrid2D` | `engine::math` (`astar_2d.h`) | Populate walkability from `BuildAStarGridFromTilemap(map, &out_grid)`. |
| **Sound effects (non-positional)** | `AudioEngine::PlaySfx` | `engine::audio` (`audio_engine.h`) | Use `PlaySfxAt(handle, x, y, vol)` for world-space stereo panning relative to `SetListenerPosition`. |
| **Streaming background music** | `AudioEngine::PlayMusic` | `engine::audio` (`audio_engine.h`) | Never use `PlayMusic` for rapid overlapping SFX; pre-load short SFX via `LoadSound`. |
| **In-game menus, HUD bars, sliders, buttons** | `UIContext` | `engine::ui` (`ui_context.h`) | Use `ComputeAnchoredRect` (not deprecated `AnchorRect`) for resolution-independent layouts. |
| **Hitboxes, rays, camera bounds, dev tuning** | `DebugDraw2D`, `DevConsole`, `StatsOverlay` | `engine::debug` (`debug.h`) | Never ship gameplay visuals on `DebugDraw2D`; keep it toggleable for development. |
| **Simple player prefs / high scores / key-value saves** | `SaveState` | `engine::serialization` (`save_state.h`) | Use `engine::ecs::SceneSerializer` to round-trip entire ECS `Registry` hierarchies and components. |
| **Game project metadata (`.age`)** | `ProjectManifest` | `engine::serialization` (`project_manifest.h`) | Layer 1 standalone metadata; zero ECS dependency. |
| **Main window & fixed-step game loop** | `engine::app::Application` | `engine::app` (`engine/app/application.h`) | Use raw `engine::platform::Window::Create` only when embedding inside a custom host loop. |
| **Delayed / repeating callbacks** | `TimerManager` | `engine::core` (`timer.h`) | Built into `Application::GetTimers()`; also available standalone inside Lua (`engine.after` / `engine.every`). |

---

## Related Docs

* [Canonical Frame Loop & Render Pass Ordering](frame_loop_and_render_passes.md)
* [Architecture Overview](../architecture/overview.md)
* [Migration Guide v0.2](../migrations/v0.2.md)
