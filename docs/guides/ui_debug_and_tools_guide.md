# UI, Debug Overlays & Authoring Tools Guide

Practical guide covering immediate-mode 2D UI (`UIContext`), runtime diagnostics (`DevConsole`, `StatsOverlay`), project persistence (`SaveState`, `ProjectManifest`), and standalone tools (`editor`, `age_runtime`, `age_cli`).

---

## 1. Immediate-Mode 2D UI (`UIContext`)

`engine::ui::UIContext` ([include/engine/ui/ui_context.h](../../include/engine/ui/ui_context.h)) renders crisp bottom-left screen-space HUDs inside an active `PrimitiveRenderer::BeginBatch(width, height)` pass, paired with responsive layout helpers in [include/engine/ui/rect.h](../../include/engine/ui/rect.h).

### Frame Lifecycle & Layout
1. Start screen-space batching (`PrimitiveRenderer::BeginBatch(width, height)` — bottom-left Y-up).
2. Call `ui.BeginFrame(height)` (reads `Input::GetMousePositionBottomLeft(height)` and `MouseButton::Left` automatically).
3. Compute anchored rectangles relative to `Rect root{0.0f, 0.0f, width, height}` via `ComputeAnchoredRect(root, Anchor::TopRight, size, offset, pad)` (`Anchor::TopLeft`..`Anchor::BottomRight`, `Anchor::Stretch`).
4. Call widgets (`Panel`, `NineSlicePanel`, `Label`, `Button`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`, `IsHovered`, `IsDragging`).
5. End with `ui.EndFrame()` and `PrimitiveRenderer::EndBatch()`.

```cpp
ui_.BeginFrame(height);

const engine::ui::Rect screen{0.0f, 0.0f, width, height};
const engine::ui::Rect hud_panel =
    engine::ui::ComputeAnchoredRect(screen, engine::ui::Anchor::TopLeft, {280.0f, 150.0f},
                                    {0.0f, 0.0f}, /*pad=*/16.0f);

ui_.NineSlicePanel(hud_panel, panel_tex_, {12.0f, 12.0f, 12.0f, 12.0f});
ui_.ProgressBar({hud_panel.x + 16.0f, hud_panel.y + 104.0f, 248.0f, 18.0f}, hp_01);

if (ui_.Slider("vol", {hud_panel.x + 16.0f, hud_panel.y + 68.0f, 248.0f, 22.0f},
               &volume_, 0.0f, 1.0f, "Volume", font_)) {
  engine::audio::AudioEngine::SetMasterVolume(volume_);
}
ui_.Toggle("mute", {hud_panel.x + 16.0f, hud_panel.y + 40.0f, 180.0f, 20.0f},
           &muted_, "Mute Audio", font_);
ui_.TextInput("name", {hud_panel.x + 16.0f, hud_panel.y + 12.0f, 140.0f, 22.0f},
              &player_name_, 16, font_);

const engine::ui::Rect play_btn{hud_panel.x + 168.0f, hud_panel.y + 12.0f, 96.0f, 22.0f};
if (ui_.Button("play", play_btn, "Start", font_)) {
  // Clicked or activated via focus navigation
}

ui_.EndFrame();
```

### Keyboard & Gamepad Focus Navigation
Call `ui_.FocusNext()`, `ui_.FocusPrev()`, and `ui_.ActivateFocused()` when navigation keys or D-pad buttons trigger (`Input::IsActionJustPressed`), or inspect/override focus with `SetFocusedId(id)` / `GetFocusedId()`.

---

## 2. In-Engine Debug Overlays (`DevConsole`, `StatsOverlay`)

* **`DevConsole`** ([include/engine/debug/dev_console.h](../../include/engine/debug/dev_console.h)):
  * Register runtime commands via `RegisterCommand(name, description, fn)` where `fn` takes `const std::vector<std::string>& args` and returns a log `std::string`.
  * Call `Update()` during simulation, toggle via `Toggle()` / `SetOpen(bool)`, or invoke programmatically via `Execute("spawn hero")`.
  * Draw inside a screen-space UI pass with `console.Render(width, height, font)`.
* **`StatsOverlay`** ([include/engine/debug/stats_overlay.h](../../include/engine/debug/stats_overlay.h)):
  * Call `stats.Update(dt)` each frame and `stats.Render(width, height, font)` in your HUD pass to display FPS, frame time (ms), and `PrimitiveRenderer::GetStats()` draw-call counters.

```cpp
// During OnInit():
console_.RegisterCommand("heal", "Restore player HP", [&](const std::vector<std::string>&) {
  player_hp_ = 100.0f;
  return std::string("Player healed to 100 HP");
});

// During OnUpdate(dt):
stats_.Update(dt);
console_.Update();
if (engine::input::Input::IsActionJustPressed("toggle_console")) {
  console_.Toggle();
}

// During HUD pass (after world rendering):
stats_.Render(width, height, font_);
console_.Render(width, height, font_);
```

---

## 3. Project Manifests, Save Data & Standalone Tools

* **`ProjectManifest` (`project.age`)** ([include/engine/serialization/project_manifest.h](../../include/engine/serialization/project_manifest.h)): Tracks `name`, `start_scene`, and ordered `scenes` via `SaveToFile()` / `LoadFromFile()`.
* **`SaveState`** ([include/engine/serialization/save_state.h](../../include/engine/serialization/save_state.h)): Line-oriented `key=value` store with `SetInt`, `SetUint32`, `SetFloat`, `SetBool`, `SetString`, and corresponding typed getters. Write runtime test/save files into `std::filesystem::temp_directory_path()`.
* **2D Editor (`tools/editor/`)**: Run `make editor` (`./build/tools/editor`) for ImGui docked Hierarchy, Inspector, Asset Browser, Sprite Editor, and FBO Scene/Game viewports.
* **Standalone Runtime (`tools/runtime/`)**: Run `./build/tools/age_runtime <path/to/project.age|scene.scene>` to play a serialized project outside the editor.
* **Offline Developer CLI (`tools/age_cli/`)**: Run `python3 tools/age_cli/age_tool.py` (`atlas-convert`, `tilemap-inspect`, `scaffold-lua`, `validate`); see [`tools/age_cli/README.md`](../../tools/age_cli/README.md).
* **Composite Sprite Packing CLI (`tools/sprite_pipeline/`)**: Run `python3 tools/sprite_pipeline/sprite_pack.py` (`init-rig`, `preview`, `normalize`, `pack`, `equip`, `build`); see [Composite Sprites & Packing Guide](composite_sprites_and_packing.md).
