#ifndef ENGINE_UI_UI_CONTEXT_H_
#define ENGINE_UI_UI_CONTEXT_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/font.h"
#include "engine/renderer/hal/texture.h"
#include "engine/ui/rect.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace engine::ui {

struct ButtonStyle {
  engine::renderer::draw2d::Color normal_color =
      engine::renderer::draw2d::Color(0.22f, 0.25f, 0.32f, 1.0f);
  engine::renderer::draw2d::Color hover_color =
      engine::renderer::draw2d::Color(0.32f, 0.36f, 0.45f, 1.0f);
  engine::renderer::draw2d::Color active_color =
      engine::renderer::draw2d::Color(0.16f, 0.18f, 0.24f, 1.0f);
  engine::renderer::draw2d::Color border_color =
      engine::renderer::draw2d::Color(0.55f, 0.60f, 0.70f, 1.0f);
  engine::renderer::draw2d::Color focus_border_color =
      engine::renderer::draw2d::Color(0.95f, 0.80f, 0.25f, 1.0f);
  engine::renderer::draw2d::Color text_color = engine::renderer::draw2d::Color::White();
  std::shared_ptr<engine::renderer::hal::Texture2D> texture = nullptr;
};

/**
 * @brief Immediate-mode 2D UI context supporting anchored layouts, 9-Slice
 * panels, labels, buttons, progress bars, sliders, toggles, text inputs,
 * mouse hit-testing, and keyboard/gamepad focus navigation.
 */
class UIContext {
 public:
  [[deprecated(
      "Use BeginFrame(const engine::math::Vector2& mouse_pos) with "
      "Application::GetVirtualMousePosition() or Input::GetMousePositionBottomLeft().")]]
  void BeginFrame(float viewport_height);
  void BeginFrame(const engine::math::Vector2& mouse_pos);
  void BeginFrame(const engine::math::Vector2& mouse_pos, bool mouse_down);
  void EndFrame();

  bool IsHovered(const Rect& bounds) const;
  bool IsDragging(const std::string& id, const Rect& bounds,
                  engine::math::Vector2* out_delta = nullptr);

  void Panel(const Rect& bounds, const engine::renderer::draw2d::Color& bg_color,
             const engine::renderer::draw2d::Color& border_color =
                 engine::renderer::draw2d::Color(0.0f, 0.0f, 0.0f, 0.0f),
             float border_thickness = 1.0f,
             const std::shared_ptr<engine::renderer::hal::Texture2D>& texture = nullptr) const;

  /**
   * @brief Draws a 9-Slice scaled texture panel preserving crisp corner/edge
   * border proportions at any destination size.
   */
  void NineSlicePanel(
      const Rect& bounds, const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
      const NineSliceBorder& border,
      const engine::renderer::draw2d::Color& tint = engine::renderer::draw2d::Color::White()) const;

  void Label(const std::string& text, const engine::math::Vector2& position,
             const std::shared_ptr<engine::renderer::draw2d::Font>& font,
             const engine::renderer::draw2d::Color& color =
                 engine::renderer::draw2d::Color::White()) const;

  bool Button(const std::string& id, const Rect& bounds, const std::string& label,
              const std::shared_ptr<engine::renderer::draw2d::Font>& font,
              const ButtonStyle& style = ButtonStyle{});

  void ProgressBar(const Rect& bounds, float value_01,
                   const engine::renderer::draw2d::Color& fill_color =
                       engine::renderer::draw2d::Color(0.24f, 0.82f, 0.45f, 1.0f),
                   const engine::renderer::draw2d::Color& bg_color =
                       engine::renderer::draw2d::Color(0.14f, 0.16f, 0.22f, 1.0f),
                   const engine::renderer::draw2d::Color& border_color =
                       engine::renderer::draw2d::Color(0.55f, 0.60f, 0.70f, 1.0f)) const;

  bool Slider(const std::string& id, const Rect& bounds, float* value, float min_val, float max_val,
              const std::string& label,
              const std::shared_ptr<engine::renderer::draw2d::Font>& font);

  bool Toggle(const std::string& id, const Rect& bounds, bool* value, const std::string& label,
              const std::shared_ptr<engine::renderer::draw2d::Font>& font);

  bool TextInput(const std::string& id, const Rect& bounds, std::string* buffer,
                 std::size_t max_len, const std::shared_ptr<engine::renderer::draw2d::Font>& font);

  // Clipping / scissor stack (flushes PrimitiveRenderer before state changes)
  void PushClipRect(const Rect& bounds);
  void PopClipRect();
  std::size_t GetClipStackDepth() const {
    return clip_stack_.size();
  }
  const Rect* GetActiveClipRect() const {
    return clip_stack_.empty() ? nullptr : &clip_stack_.back();
  }

  // Keyboard / gamepad focus navigation
  void FocusNext();
  void FocusPrev();
  void ActivateFocused();
  void SetFocusedId(const std::string& id);
  const std::string& GetFocusedId() const {
    return focused_id_;
  }

  const engine::math::Vector2& GetMousePosition() const {
    return mouse_pos_;
  }
  bool IsMouseDown() const {
    return mouse_down_;
  }

 private:
  void RegisterFocusable(const std::string& id);

  engine::math::Vector2 mouse_pos_{0.0f, 0.0f};
  engine::math::Vector2 prev_mouse_pos_{0.0f, 0.0f};
  bool mouse_down_ = false;
  bool prev_mouse_down_ = false;
  std::string active_id_;
  std::string focused_id_;
  bool activate_focused_ = false;
  std::string frame_typed_chars_;
  std::vector<std::string> focus_order_;
  std::vector<std::string> prev_focus_order_;
  std::vector<Rect> clip_stack_;
};

}  // namespace engine::ui

#endif  // ENGINE_UI_UI_CONTEXT_H_
