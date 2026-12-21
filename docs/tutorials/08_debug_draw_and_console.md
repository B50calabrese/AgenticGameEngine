# Tutorial 08: `DebugDraw2D` & `DevConsole`

* **Source**: [`demos/tutorials/08_debug_draw_and_console/main.cpp`](../../demos/tutorials/08_debug_draw_and_console/main.cpp)
* **Run**: `make tut-08` (headless: `./build/demos/tut_08_debug_draw_and_console --frames 5`)
* **Systems**: `engine::debug::{DebugDraw2D, DevConsole, StatsOverlay}`, `engine::physics::Raycast2D`, `engine::ecs::Camera2DSystem`.

## Key Concepts

1. **Const-Safe Debug Overlays**: `DebugDraw2D::DrawColliders(registry)` and `Raycast2D(registry, ...)` iterate using `Registry::GetView() const` with zero `const_cast`.
2. **Pass Ordering**: Flush `DebugDraw2D::Flush(vp)` in world space **after** world geometry (and lightmap composite if used), then render `StatsOverlay::Render(...)` and `DevConsole::Render(...)` in screen space.
3. **Custom Runtime Commands**: Register lambdas with `console_.RegisterCommand("toggle_debug", description, fn)` and invoke them interactively or programmatically via `console_.Execute("toggle_debug")`.

## Related Docs

* [Debug Subsystem](../subsystems/debug.md)
* [Canonical Frame Loop & Render Pass Ordering](../guides/frame_loop_and_render_passes.md)
