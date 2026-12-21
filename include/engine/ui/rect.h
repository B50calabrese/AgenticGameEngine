#ifndef ENGINE_UI_RECT_H_
#define ENGINE_UI_RECT_H_

#include "engine/math/vector2.h"

namespace engine::ui {

/**
 * @brief Axis-aligned 2D rectangle in screen/UI space (bottom-left origin).
 */
struct Rect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;

  bool Contains(const engine::math::Vector2& point) const {
    return point.x >= x && point.x <= (x + width) && point.y >= y && point.y <= (y + height);
  }

  bool Overlaps(const Rect& other) const {
    return x < (other.x + other.width) && (x + width) > other.x && y < (other.y + other.height) &&
           (y + height) > other.y;
  }
};

/**
 * @brief Responsive layout anchor positions relative to a parent Rect.
 */
enum class Anchor {
  TopLeft = 0,
  TopCenter,
  TopRight,
  CenterLeft,
  Center,
  CenterRight,
  BottomLeft,
  BottomCenter,
  BottomRight,
  Stretch
};

/**
 * @brief Pixel border insets for 9-Slice scalable UI sprites.
 */
struct NineSliceBorder {
  float left = 8.0f;
  float right = 8.0f;
  float top = 8.0f;
  float bottom = 8.0f;
};

/**
 * @brief Computes a child Rect anchored inside `parent` (bottom-left origin).
 */
inline Rect ComputeAnchoredRect(const Rect& parent, Anchor anchor,
                                const engine::math::Vector2& size,
                                const engine::math::Vector2& offset = {0.0f, 0.0f},
                                float pad = 0.0f) {
  if (anchor == Anchor::Stretch) {
    const float w = parent.width - 2.0f * pad;
    const float h = parent.height - 2.0f * pad;
    return {parent.x + pad + offset.x, parent.y + pad + offset.y, w > 0.0f ? w : 0.0f,
            h > 0.0f ? h : 0.0f};
  }

  float rx = parent.x + pad;
  float ry = parent.y + pad;

  switch (anchor) {
    case Anchor::TopLeft:
      rx = parent.x + pad;
      ry = parent.y + parent.height - size.y - pad;
      break;
    case Anchor::TopCenter:
      rx = parent.x + (parent.width - size.x) * 0.5f;
      ry = parent.y + parent.height - size.y - pad;
      break;
    case Anchor::TopRight:
      rx = parent.x + parent.width - size.x - pad;
      ry = parent.y + parent.height - size.y - pad;
      break;
    case Anchor::CenterLeft:
      rx = parent.x + pad;
      ry = parent.y + (parent.height - size.y) * 0.5f;
      break;
    case Anchor::Center:
      rx = parent.x + (parent.width - size.x) * 0.5f;
      ry = parent.y + (parent.height - size.y) * 0.5f;
      break;
    case Anchor::CenterRight:
      rx = parent.x + parent.width - size.x - pad;
      ry = parent.y + (parent.height - size.y) * 0.5f;
      break;
    case Anchor::BottomLeft:
      rx = parent.x + pad;
      ry = parent.y + pad;
      break;
    case Anchor::BottomCenter:
      rx = parent.x + (parent.width - size.x) * 0.5f;
      ry = parent.y + pad;
      break;
    case Anchor::BottomRight:
      rx = parent.x + parent.width - size.x - pad;
      ry = parent.y + pad;
      break;
    case Anchor::Stretch:
    default:
      break;
  }

  return {rx + offset.x, ry + offset.y, size.x, size.y};
}

/**
 * @brief Compatibility alias for ComputeAnchoredRect().
 */
[[deprecated("Use ComputeAnchoredRect (removed in 0.3.0)")]] inline Rect AnchorRect(
    const Rect& parent, Anchor anchor, const engine::math::Vector2& size,
    const engine::math::Vector2& offset = {0.0f, 0.0f}, float pad = 0.0f) {
  return ComputeAnchoredRect(parent, anchor, size, offset, pad);
}

}  // namespace engine::ui

#endif  // ENGINE_UI_RECT_H_
