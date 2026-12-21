#ifndef ENGINE_DEBUG_STATS_OVERLAY_H_
#define ENGINE_DEBUG_STATS_OVERLAY_H_

#include "engine/renderer/draw2d/font.h"

#include <memory>

namespace engine::debug {

/**
 * @brief Performance & Render Stats HUD Overlay (FPS, frame time, draw calls).
 */
class StatsOverlay {
 public:
  void Update(float dt_seconds);

  void Toggle() {
    is_visible_ = !is_visible_;
  }
  void SetVisible(bool visible) {
    is_visible_ = visible;
  }
  bool IsVisible() const {
    return is_visible_;
  }

  float GetFps() const {
    return fps_;
  }
  float GetFrameTimeMs() const {
    return frame_time_ms_;
  }

  void Render(float viewport_width, float viewport_height,
              const std::shared_ptr<engine::renderer::draw2d::Font>& font) const;

 private:
  bool is_visible_ = true;
  float fps_ = 0.0f;
  float frame_time_ms_ = 0.0f;
};

}  // namespace engine::debug

#endif  // ENGINE_DEBUG_STATS_OVERLAY_H_
