# UI Subsystem

The **UI** subsystem (`engine::ui`) provides lightweight immediate-mode 2D UI primitives, responsive layout anchoring (`ComputeAnchoredRect` / `AnchorRect`), 9-Slice scalable textured panels, interactive widgets (`Button`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`), mouse hit-testing/dragging, and keyboard/gamepad focus navigation built cleanly on top of `PrimitiveRenderer`, `Input`, and `Font`.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/ui/rect.h`, `include/engine/ui/ui_context.h`
* **Internal Source**: `src/engine/ui/ui_context.cpp`
* **Tests**: `tests/ui_test.cpp`, `tests/m13_test.cpp`, `tests/tilemap_ecs_test.cpp`
* **Demos**: `demos/ui_demo/main.cpp`, `demos/m13_demo/main.cpp`

---

## 1. Public API Surface

Public headers live in `include/engine/ui/`:

### A. Geometry, Anchors & 9-Slice (`rect.h`)

| Type / Function | Definition | Description |
| :--- | :--- | :--- |
| `Rect` | `{ float x = 0, y = 0, width = 0, height = 0; }` | Bottom-left-origin axis-aligned 2D rectangle with `Contains(Vector2 point)` and `Overlaps(Rect other)`. |
| `Anchor` | `TopLeft`, `TopCenter`, `TopRight`, `CenterLeft`, `Center`, `CenterRight`, `BottomLeft`, `BottomCenter`, `BottomRight`, `Stretch` | Anchor alignment modes relative to a parent `Rect`. |
| `NineSliceBorder` | `{ float left = 8.0f, right = 8.0f, top = 8.0f, bottom = 8.0f; }` | Pixel border insets for 9-Slice scalable UI sprites. |
| `ComputeAnchoredRect` | `Rect ComputeAnchoredRect(const Rect& parent, Anchor anchor, const Vector2& size, const Vector2& offset = {0, 0}, float pad = 0)` | Computes a responsive child `Rect` inside `parent` using bottom-left coordinates (`AnchorRect` forwards here for compatibility). |

### B. `ButtonStyle` & `UIContext` (`ui_context.h`)

* **`ButtonStyle`**: Configures `normal_color`, `hover_color`, `active_color`, `border_color`, `focus_border_color`, `text_color`, and optional `texture`.
* **`UIContext` Lifecycle & Queries**:
  - `void BeginFrame(const engine::math::Vector2& mouse_pos)` — Recommended overload accepting bottom-left coordinates (e.g., `Application::GetVirtualMousePosition()` or `Input::GetMousePositionBottomLeft(h)`) and automatically polling `Input::IsMouseButtonPressed(MouseButton::Left)` and `Input::ConsumeTypedChars()`.
  - `void BeginFrame(const engine::math::Vector2& mouse_pos, bool mouse_down)` — Explicit input overload for custom coordinates or headless unit tests.
  - `[[deprecated]] void BeginFrame(float viewport_height)` — Legacy overload retained for `0.2.x` compatibility; migrate to `BeginFrame(const engine::math::Vector2& mouse_pos)`.
  - `void EndFrame()` — Finalizes focus order and per-frame button release tracking.
  - `bool IsHovered(const Rect& bounds) const`
  - `bool IsDragging(const std::string& id, const Rect& bounds, engine::math::Vector2* out_delta = nullptr)`
  - `const engine::math::Vector2& GetMousePosition() const` / `bool IsMouseDown() const`
* **Widgets**:
  - `void Panel(const Rect& bounds, const Color& bg_color, const Color& border_color = Color(0,0,0,0), float border_thickness = 1.0f, const std::shared_ptr<Texture2D>& texture = nullptr) const`
  - `void NineSlicePanel(const Rect& bounds, const std::shared_ptr<Texture2D>& texture, const NineSliceBorder& border, const Color& tint = Color::White()) const`
  - `void Label(const std::string& text, const Vector2& position, const std::shared_ptr<Font>& font, const Color& color = Color::White()) const`
  - `bool Button(const std::string& id, const Rect& bounds, const std::string& label, const std::shared_ptr<Font>& font, const ButtonStyle& style = ButtonStyle{})` *(returns `true` on click or `ActivateFocused()`)*
  - `void ProgressBar(const Rect& bounds, float value_01, const Color& fill_color = ..., const Color& bg_color = ..., const Color& border_color = ...) const`
  - `bool Slider(const std::string& id, const Rect& bounds, float* value, float min_val, float max_val, const std::string& label, const std::shared_ptr<Font>& font)` *(returns `true` when changed)*
  - `bool Toggle(const std::string& id, const Rect& bounds, bool* value, const std::string& label, const std::shared_ptr<Font>& font)` *(returns `true` when toggled)*
  - `bool TextInput(const std::string& id, const Rect& bounds, std::string* buffer, std::size_t max_len, const std::shared_ptr<Font>& font)` *(returns `true` while text changed)*
* **Keyboard / Gamepad Focus Navigation**:
  - `void FocusNext()`, `void FocusPrev()`, `void ActivateFocused()`, `void SetFocusedId(const std::string& id)`, `const std::string& GetFocusedId() const`

---

## 2. Usage Example (Anchored Layout, 9-Slice & Widgets)

```cpp
#include <engine/engine.h>

// Inside Application::OnRender(float width, float height):
engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
ui_.BeginFrame(height);

const engine::ui::Rect viewport{0.0f, 0.0f, width, height};
const auto hud_panel = engine::ui::ComputeAnchoredRect(
    viewport, engine::ui::Anchor::TopLeft, {340.0f, 260.0f}, {0.0f, 0.0f}, 20.0f);

if (panel_tex_) {
  ui_.NineSlicePanel(hud_panel, panel_tex_, {12.0f, 12.0f, 12.0f, 12.0f});
} else {
  ui_.Panel(hud_panel, engine::renderer::draw2d::Color(0.13f, 0.15f, 0.21f, 0.95f),
            engine::renderer::draw2d::Color(0.35f, 0.40f, 0.52f, 1.0f), 2.0f);
}

ui_.Label("Player HUD", {hud_panel.x + 16.0f, hud_panel.y + 224.0f}, font_);
ui_.ProgressBar({hud_panel.x + 16.0f, hud_panel.y + 190.0f, 200.0f, 20.0f}, hp_ratio_);
ui_.Slider("vol", {hud_panel.x + 16.0f, hud_panel.y + 135.0f, 240.0f, 32.0f},
           &volume_, 0.0f, 1.0f, "Volume", font_);
ui_.Toggle("mute", {hud_panel.x + 16.0f, hud_panel.y + 90.0f, 200.0f, 32.0f},
           &muted_, "Muted", font_);
ui_.TextInput("name", {hud_panel.x + 16.0f, hud_panel.y + 45.0f, 240.0f, 32.0f},
              &player_name_, 24, font_);

if (ui_.Button("play", {hud_panel.x + 16.0f, hud_panel.y + 8.0f, 140.0f, 30.0f},
               "Start", font_)) {
  // Handle click or focus activation
}

ui_.EndFrame();
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
```

---

## 3. Demo Validation & Related ADRs

```bash
make tech-ui-physics
./build/demos/tech_ui_camera_physics --frames 10
```

## v0.2.0 Notes

* Prefer `engine::ui::ComputeAnchoredRect(...)` over the `[[deprecated]]` `AnchorRect(...)` alias (scheduled for removal in `0.3.0`).
* Uses `engine::renderer::draw2d::{Color, Font}` and `engine::renderer::hal::Texture2D`.

* **Related ADRs**: [ADR 0012 - Immediate-Mode UI & Debug Overlay](../adr/0012-immediate-mode-ui-and-debug-overlay.md), [ADR 0014 - Responsive UI, Physics Queries & Camera2D](../adr/0014-responsive-ui-physics-queries-and-camera2d.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
