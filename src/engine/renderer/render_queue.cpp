#include "engine/renderer/render_queue.h"

#include "engine/renderer/primitive_renderer.h"

#include <algorithm>

namespace engine::renderer {

void RenderQueue::SubmitQuad(const engine::math::Vector2& position,
                             const engine::math::Vector2& size, const Color& color, float z_index,
                             float rotation_radians) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = color;
  item.z_index = z_index;
  item.rotation_radians = rotation_radians;
  commands_.push_back(std::move(item));
}

void RenderQueue::SubmitTexturedQuad(const engine::math::Vector2& position,
                                     const engine::math::Vector2& size,
                                     const std::shared_ptr<Texture2D>& texture, const Color& tint,
                                     float z_index, float rotation_radians) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = tint;
  item.texture = texture;
  item.z_index = z_index;
  item.rotation_radians = rotation_radians;
  commands_.push_back(std::move(item));
}

void RenderQueue::SubmitTexturedQuad(const engine::math::Vector2& position,
                                     const engine::math::Vector2& size,
                                     const std::shared_ptr<Texture2D>& texture,
                                     const SpriteDrawParams& params, float z_index) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = params.tint;
  item.texture = texture;
  item.z_index = z_index;
  item.rotation_radians = params.rotation_radians;
  item.has_sprite_params = true;
  item.sprite_params = params;
  commands_.push_back(std::move(item));
}

void RenderQueue::Flush(const engine::math::Matrix4& view_projection) {
  if (commands_.empty()) {
    return;
  }

  std::stable_sort(
      commands_.begin(), commands_.end(),
      [](const RenderCommandItem& a, const RenderCommandItem& b) { return a.z_index < b.z_index; });

  PrimitiveRenderer::BeginBatch(view_projection);

  for (const auto& cmd : commands_) {
    if (cmd.texture && cmd.has_sprite_params) {
      PrimitiveRenderer::DrawTexturedQuad(cmd.position, cmd.size, cmd.texture, cmd.sprite_params);
    } else if (cmd.texture) {
      PrimitiveRenderer::DrawTexturedQuad(cmd.position, cmd.size, cmd.texture, cmd.rotation_radians,
                                          cmd.color);
    } else if (cmd.rotation_radians != 0.0f) {
      PrimitiveRenderer::DrawRotatedQuad(cmd.position, cmd.size, cmd.rotation_radians, cmd.color);
    } else {
      PrimitiveRenderer::DrawQuad(cmd.position, cmd.size, cmd.color);
    }
  }

  PrimitiveRenderer::EndBatch();
  commands_.clear();
}

void RenderQueue::Clear() {
  commands_.clear();
}

float RenderQueue::ComputeYSortZ(float foot_y, float band_base, float band_scale) {
  return band_base - foot_y * band_scale;
}

engine::math::Vector2 RenderQueue::ComputeParallaxPosition(
    const engine::math::Vector2& base_position, const engine::math::Vector2& camera_position,
    const engine::math::Vector2& scroll_factor) {
  return {base_position.x + camera_position.x * (1.0f - scroll_factor.x),
          base_position.y + camera_position.y * (1.0f - scroll_factor.y)};
}

}  // namespace engine::renderer
