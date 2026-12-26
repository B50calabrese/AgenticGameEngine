#include "engine/ui/ui_context.h"

#include "engine/input/input.h"
#include "engine/input/mouse_button_codes.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engine::ui {

void UIContext::BeginFrame(float viewport_height) {
  const auto ui_pos = engine::input::Input::GetMousePositionBottomLeft(viewport_height);
  BeginFrame(ui_pos);
}

void UIContext::BeginFrame(const engine::math::Vector2& mouse_pos) {
  const bool is_down = engine::input::Input::IsMouseButtonPressed(engine::input::MouseButton::Left);
  BeginFrame(mouse_pos, is_down);
}

void UIContext::BeginFrame(const engine::math::Vector2& mouse_pos, bool mouse_down) {
  prev_mouse_pos_ = mouse_pos_;
  prev_mouse_down_ = mouse_down_;
  mouse_pos_ = mouse_pos;
  mouse_down_ = mouse_down;
  prev_focus_order_ = focus_order_;
  focus_order_.clear();
  frame_typed_chars_ = engine::input::Input::ConsumeTypedChars();
}

void UIContext::EndFrame() {
  if (!clip_stack_.empty()) {
    engine::renderer::draw2d::PrimitiveRenderer::Flush();
    clip_stack_.clear();
    engine::renderer::hal::RenderCommand::DisableScissor();
  }
  if (!mouse_down_) {
    active_id_.clear();
  }
  activate_focused_ = false;
}

void UIContext::PushClipRect(const Rect& bounds) {
  Rect clipped{bounds.x, bounds.y, std::max(0.0f, bounds.width), std::max(0.0f, bounds.height)};
  if (!clip_stack_.empty()) {
    const Rect& parent = clip_stack_.back();
    const float nx0 = std::max(clipped.x, parent.x);
    const float ny0 = std::max(clipped.y, parent.y);
    const float nx1 = std::min(clipped.x + clipped.width, parent.x + parent.width);
    const float ny1 = std::min(clipped.y + clipped.height, parent.y + parent.height);
    clipped = {nx0, ny0, std::max(0.0f, nx1 - nx0), std::max(0.0f, ny1 - ny0)};
  }

  engine::renderer::draw2d::PrimitiveRenderer::Flush();
  clip_stack_.push_back(clipped);
  const auto sx = static_cast<std::uint32_t>(std::max(0.0f, std::floor(clipped.x)));
  const auto sy = static_cast<std::uint32_t>(std::max(0.0f, std::floor(clipped.y)));
  const auto sw = static_cast<std::uint32_t>(std::max(0.0f, std::ceil(clipped.width)));
  const auto sh = static_cast<std::uint32_t>(std::max(0.0f, std::ceil(clipped.height)));
  engine::renderer::hal::RenderCommand::SetScissor(sx, sy, sw, sh);
}

void UIContext::PopClipRect() {
  if (clip_stack_.empty()) {
    return;
  }
  engine::renderer::draw2d::PrimitiveRenderer::Flush();
  clip_stack_.pop_back();
  if (clip_stack_.empty()) {
    engine::renderer::hal::RenderCommand::DisableScissor();
    return;
  }
  const Rect& restored = clip_stack_.back();
  const auto sx = static_cast<std::uint32_t>(std::max(0.0f, std::floor(restored.x)));
  const auto sy = static_cast<std::uint32_t>(std::max(0.0f, std::floor(restored.y)));
  const auto sw = static_cast<std::uint32_t>(std::max(0.0f, std::ceil(restored.width)));
  const auto sh = static_cast<std::uint32_t>(std::max(0.0f, std::ceil(restored.height)));
  engine::renderer::hal::RenderCommand::SetScissor(sx, sy, sw, sh);
}

bool UIContext::IsHovered(const Rect& bounds) const {
  return bounds.Contains(mouse_pos_);
}

bool UIContext::IsDragging(const std::string& id, const Rect& bounds,
                           engine::math::Vector2* out_delta) {
  if (mouse_down_ && !prev_mouse_down_ && IsHovered(bounds)) {
    active_id_ = id;
  }
  if (active_id_ == id && mouse_down_) {
    if (out_delta != nullptr) {
      *out_delta = mouse_pos_ - prev_mouse_pos_;
    }
    return true;
  }
  return false;
}

void UIContext::RegisterFocusable(const std::string& id) {
  focus_order_.push_back(id);
}

void UIContext::FocusNext() {
  const auto& order = !focus_order_.empty() ? focus_order_ : prev_focus_order_;
  if (order.empty()) {
    return;
  }
  auto it = std::find(order.begin(), order.end(), focused_id_);
  if (it == order.end() || std::next(it) == order.end()) {
    focused_id_ = order.front();
  } else {
    focused_id_ = *std::next(it);
  }
}

void UIContext::FocusPrev() {
  const auto& order = !focus_order_.empty() ? focus_order_ : prev_focus_order_;
  if (order.empty()) {
    return;
  }
  auto it = std::find(order.begin(), order.end(), focused_id_);
  if (it == order.end() || it == order.begin()) {
    focused_id_ = order.back();
  } else {
    focused_id_ = *std::prev(it);
  }
}

void UIContext::ActivateFocused() {
  activate_focused_ = true;
}

void UIContext::SetFocusedId(const std::string& id) {
  focused_id_ = id;
}

void UIContext::Panel(const Rect& bounds, const engine::renderer::draw2d::Color& bg_color,
                      const engine::renderer::draw2d::Color& border_color, float border_thickness,
                      const std::shared_ptr<engine::renderer::hal::Texture2D>& texture) const {
  if (texture) {
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
        {bounds.x, bounds.y}, {bounds.width, bounds.height}, texture, bg_color);
  } else {
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad({bounds.x, bounds.y},
                                                          {bounds.width, bounds.height}, bg_color);
  }
  if (border_color.a > 0.0f && border_thickness > 0.0f) {
    engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
        bounds.x, bounds.y, bounds.width, bounds.height, border_color, border_thickness);
  }
}

void UIContext::NineSlicePanel(const Rect& bounds,
                               const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                               const NineSliceBorder& border,
                               const engine::renderer::draw2d::Color& tint) const {
  if (!texture || !texture->IsLoaded() || texture->GetWidth() == 0 || texture->GetHeight() == 0) {
    Panel(bounds, tint, engine::renderer::draw2d::Color(0.55f, 0.65f, 0.80f, 1.0f), 2.0f);
    return;
  }

  const float tw = static_cast<float>(texture->GetWidth());
  const float th = static_cast<float>(texture->GetHeight());
  const float l = std::min(border.left, bounds.width * 0.5f);
  const float r = std::min(border.right, bounds.width * 0.5f);
  const float b = std::min(border.bottom, bounds.height * 0.5f);
  const float t = std::min(border.top, bounds.height * 0.5f);

  const float xs[4] = {bounds.x, bounds.x + l, bounds.x + bounds.width - r,
                       bounds.x + bounds.width};
  const float ys[4] = {bounds.y, bounds.y + b, bounds.y + bounds.height - t,
                       bounds.y + bounds.height};
  const float us[4] = {0.0f, std::clamp(border.left / tw, 0.0f, 0.5f),
                       std::clamp(1.0f - border.right / tw, 0.5f, 1.0f), 1.0f};
  const float vs[4] = {0.0f, std::clamp(border.bottom / th, 0.0f, 0.5f),
                       std::clamp(1.0f - border.top / th, 0.5f, 1.0f), 1.0f};

  for (int row = 0; row < 3; ++row) {
    const float h = ys[row + 1] - ys[row];
    if (h <= 0.0f) {
      continue;
    }
    for (int col = 0; col < 3; ++col) {
      const float w = xs[col + 1] - xs[col];
      if (w <= 0.0f) {
        continue;
      }
      engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
          {xs[col], ys[row]}, {w, h}, texture, {us[col], vs[row]}, {us[col + 1], vs[row + 1]}, 0.0f,
          tint);
    }
  }
}

void UIContext::Label(const std::string& text, const engine::math::Vector2& position,
                      const std::shared_ptr<engine::renderer::draw2d::Font>& font,
                      const engine::renderer::draw2d::Color& color) const {
  if (font) {
    font->DrawString(text, position, color);
  }
}

bool UIContext::Button(const std::string& id, const Rect& bounds, const std::string& label,
                       const std::shared_ptr<engine::renderer::draw2d::Font>& font,
                       const ButtonStyle& style) {
  RegisterFocusable(id);
  const bool hovered = IsHovered(bounds);
  const bool focused = (focused_id_ == id);
  bool clicked = false;

  if (hovered && mouse_down_ && !prev_mouse_down_) {
    active_id_ = id;
    focused_id_ = id;
  }

  if (!mouse_down_ && prev_mouse_down_ && active_id_ == id) {
    if (hovered) {
      clicked = true;
    }
    active_id_.clear();
  }

  if (focused && activate_focused_) {
    clicked = true;
  }

  engine::renderer::draw2d::Color fill = style.normal_color;
  if (active_id_ == id && mouse_down_) {
    fill = style.active_color;
  } else if (hovered) {
    fill = style.hover_color;
  }

  const auto border = focused ? style.focus_border_color : style.border_color;
  Panel(bounds, fill, border, focused ? 2.5f : 1.5f, style.texture);
  if (font && !label.empty()) {
    const auto text_size = font->MeasureText(label);
    const engine::math::Vector2 text_pos(
        bounds.x + std::max(8.0f, (bounds.width - text_size.x) * 0.5f),
        bounds.y + (bounds.height - text_size.y * 0.65f) * 0.5f);
    font->DrawString(label, text_pos, style.text_color);
  }

  return clicked;
}

void UIContext::ProgressBar(const Rect& bounds, float value_01,
                            const engine::renderer::draw2d::Color& fill_color,
                            const engine::renderer::draw2d::Color& bg_color,
                            const engine::renderer::draw2d::Color& border_color) const {
  const float clamped = std::clamp(value_01, 0.0f, 1.0f);
  Panel(bounds, bg_color, border_color, 1.5f);
  if (clamped > 0.0f) {
    const float pad = 2.0f;
    const float fill_w = std::max(0.0f, (bounds.width - pad * 2.0f) * clamped);
    const float fill_h = std::max(0.0f, bounds.height - pad * 2.0f);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad({bounds.x + pad, bounds.y + pad},
                                                          {fill_w, fill_h}, fill_color);
  }
}

bool UIContext::Slider(const std::string& id, const Rect& bounds, float* value, float min_val,
                       float max_val, const std::string& label,
                       const std::shared_ptr<engine::renderer::draw2d::Font>& font) {
  if (value == nullptr || max_val <= min_val) {
    return false;
  }
  RegisterFocusable(id);
  const bool hovered = IsHovered(bounds);
  const bool focused = (focused_id_ == id);
  bool changed = false;

  if (hovered && mouse_down_ && !prev_mouse_down_) {
    active_id_ = id;
    focused_id_ = id;
  }

  if (active_id_ == id && mouse_down_ && bounds.width > 0.0f) {
    const float t = std::clamp((mouse_pos_.x - bounds.x) / bounds.width, 0.0f, 1.0f);
    const float next_val = min_val + t * (max_val - min_val);
    if (std::fabs(next_val - *value) > 1e-5f) {
      *value = next_val;
      changed = true;
    }
  }

  const float t = std::clamp((*value - min_val) / (max_val - min_val), 0.0f, 1.0f);
  const auto border = focused ? engine::renderer::draw2d::Color(0.95f, 0.80f, 0.25f, 1.0f)
                              : engine::renderer::draw2d::Color(0.55f, 0.60f, 0.70f, 1.0f);
  Panel(bounds, engine::renderer::draw2d::Color(0.15f, 0.18f, 0.24f, 1.0f), border,
        focused ? 2.5f : 1.5f);

  const float fill_w = std::max(0.0f, (bounds.width - 4.0f) * t);
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
      {bounds.x + 2.0f, bounds.y + 2.0f}, {fill_w, bounds.height - 4.0f},
      engine::renderer::draw2d::Color(0.24f, 0.62f, 0.88f, 0.9f));

  // Knob
  const float knob_x = bounds.x + t * (bounds.width - 10.0f);
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad({knob_x, bounds.y - 2.0f},
                                                        {10.0f, bounds.height + 4.0f},
                                                        engine::renderer::draw2d::Color::White());

  if (font) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s: %.2f", label.c_str(), *value);
    font->DrawString(buf, {bounds.x + 8.0f, bounds.y + bounds.height * 0.28f},
                     engine::renderer::draw2d::Color::White());
  }
  return changed;
}

bool UIContext::Toggle(const std::string& id, const Rect& bounds, bool* value,
                       const std::string& label,
                       const std::shared_ptr<engine::renderer::draw2d::Font>& font) {
  if (value == nullptr) {
    return false;
  }
  RegisterFocusable(id);
  const bool hovered = IsHovered(bounds);
  const bool focused = (focused_id_ == id);
  bool toggled = false;

  if (hovered && mouse_down_ && !prev_mouse_down_) {
    active_id_ = id;
    focused_id_ = id;
  }
  if (!mouse_down_ && prev_mouse_down_ && active_id_ == id) {
    if (hovered) {
      *value = !(*value);
      toggled = true;
    }
    active_id_.clear();
  }
  if (focused && activate_focused_) {
    *value = !(*value);
    toggled = true;
  }

  const auto bg = *value ? engine::renderer::draw2d::Color(0.20f, 0.52f, 0.34f, 1.0f)
                         : engine::renderer::draw2d::Color(0.20f, 0.22f, 0.28f, 1.0f);
  const auto border = focused ? engine::renderer::draw2d::Color(0.95f, 0.80f, 0.25f, 1.0f)
                              : engine::renderer::draw2d::Color(0.55f, 0.60f, 0.70f, 1.0f);
  Panel(bounds, bg, border, focused ? 2.5f : 1.5f);

  const float box_sz = std::max(8.0f, bounds.height - 10.0f);
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
      {bounds.x + 6.0f, bounds.y + 5.0f}, {box_sz, box_sz},
      *value ? engine::renderer::draw2d::Color(0.35f, 0.95f, 0.55f, 1.0f)
             : engine::renderer::draw2d::Color(0.35f, 0.38f, 0.45f, 1.0f));

  if (font) {
    font->DrawString(label + (*value ? " [ON]" : " [OFF]"),
                     {bounds.x + box_sz + 14.0f, bounds.y + bounds.height * 0.28f},
                     engine::renderer::draw2d::Color::White());
  }
  return toggled;
}

bool UIContext::TextInput(const std::string& id, const Rect& bounds, std::string* buffer,
                          std::size_t max_len,
                          const std::shared_ptr<engine::renderer::draw2d::Font>& font) {
  if (buffer == nullptr) {
    return false;
  }
  RegisterFocusable(id);
  const bool hovered = IsHovered(bounds);
  if (mouse_down_ && !prev_mouse_down_) {
    if (hovered) {
      focused_id_ = id;
    } else if (focused_id_ == id) {
      focused_id_.clear();
    }
  }

  const bool focused = (focused_id_ == id);
  bool changed = false;
  if (focused && !frame_typed_chars_.empty()) {
    for (char c : frame_typed_chars_) {
      if (c == '\b') {
        if (!buffer->empty()) {
          buffer->pop_back();
          changed = true;
        }
      } else if (c >= 32 && c <= 126 && buffer->size() < max_len) {
        buffer->push_back(c);
        changed = true;
      }
    }
  }

  const auto border = focused ? engine::renderer::draw2d::Color(0.95f, 0.80f, 0.25f, 1.0f)
                              : engine::renderer::draw2d::Color(0.50f, 0.55f, 0.65f, 1.0f);
  Panel(bounds, engine::renderer::draw2d::Color(0.11f, 0.13f, 0.18f, 1.0f), border,
        focused ? 2.5f : 1.5f);

  if (font) {
    const std::string display = focused ? (*buffer + "_") : *buffer;
    font->DrawString(display, {bounds.x + 10.0f, bounds.y + bounds.height * 0.28f},
                     engine::renderer::draw2d::Color::White());
  }
  return changed;
}

}  // namespace engine::ui
