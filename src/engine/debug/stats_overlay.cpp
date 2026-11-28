#include "engine/debug/stats_overlay.h"

#include <cstdio>
#include <string>

#include "engine/renderer/color.h"
#include "engine/renderer/primitive_renderer.h"

namespace engine::debug {

void StatsOverlay::Update(float dt_seconds) {
  if (dt_seconds > 0.00001f) {
    frame_time_ms_ = dt_seconds * 1000.0f;
    fps_ = 1.0f / dt_seconds;
  }
}

void StatsOverlay::Render(
    float viewport_width, float viewport_height,
    const std::shared_ptr<engine::renderer::Font>& font) const {
  if (!is_visible_) {
    return;
  }

  const float panel_w = 240.0f;
  const float panel_h = 110.0f;
  const float x = viewport_width - panel_w - 12.0f;
  const float y = viewport_height - panel_h - 12.0f;

  engine::renderer::PrimitiveRenderer::DrawQuad(
      x, y, panel_w, panel_h,
      engine::renderer::Color(0.05f, 0.07f, 0.10f, 0.85f));
  engine::renderer::PrimitiveRenderer::DrawRectOutline(
      x, y, panel_w, panel_h,
      engine::renderer::Color(0.30f, 0.70f, 0.45f, 1.0f), 1.5f);

  if (font) {
    const auto& stats = engine::renderer::PrimitiveRenderer::GetStats();
    char buf[128];
    std::snprintf(buf, sizeof(buf), "FPS: %.1f (%.2f ms)", fps_,
                  frame_time_ms_);
    font->DrawString(buf, {x + 12.0f, y + 78.0f},
                     engine::renderer::Color::Green());

    std::snprintf(buf, sizeof(buf), "Draw Calls: %u", stats.draw_calls);
    font->DrawString(buf, {x + 12.0f, y + 50.0f},
                     engine::renderer::Color::White());

    std::snprintf(buf, sizeof(buf), "Quads: %u  Lines: %u", stats.quad_count,
                  stats.line_count);
    font->DrawString(buf, {x + 12.0f, y + 22.0f},
                     engine::renderer::Color::Cyan());
  }
}

}  // namespace engine::debug
