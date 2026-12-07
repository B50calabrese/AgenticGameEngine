#ifndef TOOLS_EDITOR_VIEWPORT_MATH_H_
#define TOOLS_EDITOR_VIEWPORT_MATH_H_

#include "engine/math/vector2.h"

#include <algorithm>
#include <cstdint>

namespace editor {

struct ViewportRect {
  float min_x = 0.0f;
  float min_y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
};

inline engine::math::Vector2 ScreenToSceneWorld(const ViewportRect& vp, float mouse_x,
                                                float mouse_y, float cam_x, float cam_y,
                                                float cam_zoom) {
  const float safe_zoom = std::max(cam_zoom, 0.001f);
  const float local_x = mouse_x - vp.min_x;
  const float local_y_bl = vp.height - (mouse_y - vp.min_y);
  return {cam_x + local_x / safe_zoom, cam_y + local_y_bl / safe_zoom};
}

inline engine::math::Vector2 SceneWorldToScreen(const ViewportRect& vp,
                                                const engine::math::Vector2& world, float cam_x,
                                                float cam_y, float cam_zoom) {
  const float safe_zoom = std::max(cam_zoom, 0.001f);
  const float screen_x = vp.min_x + (world.x - cam_x) * safe_zoom;
  const float screen_y = vp.min_y + vp.height - (world.y - cam_y) * safe_zoom;
  return {screen_x, screen_y};
}

inline bool ClampViewportSize(float avail_w, float avail_h, std::uint32_t* out_w,
                              std::uint32_t* out_h) {
  if (!out_w || !out_h || avail_w < 1.0f || avail_h < 1.0f) {
    return false;
  }
  constexpr std::uint32_t kMaxViewportDim = 8192u;
  const auto w = static_cast<std::uint32_t>(avail_w);
  const auto h = static_cast<std::uint32_t>(avail_h);
  *out_w = std::clamp(w, 1u, kMaxViewportDim);
  *out_h = std::clamp(h, 1u, kMaxViewportDim);
  return true;
}

}  // namespace editor

#endif  // TOOLS_EDITOR_VIEWPORT_MATH_H_
