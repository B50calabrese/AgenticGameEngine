# Tutorial 05: Virtual Resolution & `UIContext`

* **Source**: [`demos/tutorials/05_virtual_res_and_ui/main.cpp`](../../demos/tutorials/05_virtual_res_and_ui/main.cpp)
* **Run**: `make tut-05` (headless: `./build/demos/tut_05_virtual_res_and_ui --frames 5`)
* **Systems**: `engine::app::Application` (`ScaleMode::kFitAspect`), `GetVirtualMousePosition()`, `engine::ui::UIContext`, `ComputeAnchoredRect`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`, `Button`, keyboard focus navigation (`Tab`/`Enter`).

## Key Concepts

1. **Fixed Virtual Canvas**: Set `AppConfig::virtual_width = 640`, `virtual_height = 360`, and `scale_mode = engine::app::ScaleMode::kFitAspect`. `Application::Run()` handles letterboxing and viewport/scissor clipping automatically before `OnRender(width, height)`.
2. **Virtual Mouse Remapping**: Always pass `GetVirtualMousePosition(true)` into `ui_.BeginFrame(vmouse, mouse_down)` so UI hit-testing matches the scaled viewport at any window size.
3. **Anchored Layouts**: Use `engine::ui::ComputeAnchoredRect(parent, anchor, size, offset, pad)` (replacing the `[[deprecated]]` `AnchorRect` alias).
4. **Focus Navigation**: Bind `Tab` to `ui_.FocusNext()` and `Enter` to `ui_.ActivateFocused()`.

## Related Docs

* [UI Subsystem](../subsystems/ui.md)
* [Core & App Subsystem](../subsystems/core.md)
* [Canonical Frame Loop & Render Pass Ordering](../guides/frame_loop_and_render_passes.md)
