#include "engine/renderer/draw2d/render_queue.h"

#include "engine/renderer/draw2d/primitive_renderer.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace engine::renderer::draw2d {

void RenderQueue::SubmitQuad(const engine::math::Vector2& position,
                             const engine::math::Vector2& size, const Color& color, float z_index,
                             float rotation_radians, std::uint16_t layer,
                             engine::renderer::hal::BlendMode blend_mode,
                             const std::shared_ptr<Material2D>& material) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = color;
  item.z_index = z_index;
  item.rotation_radians = rotation_radians;
  item.layer = layer;
  item.blend_mode = blend_mode;
  item.material = material;
  commands_.push_back(std::move(item));
}

void RenderQueue::SubmitTexturedQuad(
    const engine::math::Vector2& position, const engine::math::Vector2& size,
    const std::shared_ptr<engine::renderer::hal::Texture2D>& texture, const Color& tint,
    float z_index, float rotation_radians, std::uint16_t layer,
    engine::renderer::hal::BlendMode blend_mode, const std::shared_ptr<Material2D>& material) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = tint;
  item.texture = texture;
  item.z_index = z_index;
  item.rotation_radians = rotation_radians;
  item.layer = layer;
  item.blend_mode = blend_mode;
  item.material = material;
  commands_.push_back(std::move(item));
}

void RenderQueue::SubmitTexturedQuad(
    const engine::math::Vector2& position, const engine::math::Vector2& size,
    const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
    const SpriteDrawParams& params, float z_index, std::uint16_t layer,
    engine::renderer::hal::BlendMode blend_mode, const std::shared_ptr<Material2D>& material) {
  RenderCommandItem item;
  item.position = position;
  item.size = size;
  item.color = params.tint;
  item.texture = texture;
  item.z_index = z_index;
  item.rotation_radians = params.rotation_radians;
  item.has_sprite_params = true;
  item.sprite_params = params;
  item.layer = layer;
  item.blend_mode = blend_mode;
  item.material = material;
  commands_.push_back(std::move(item));
}

void RenderQueue::SubmitRegion(const engine::math::Vector2& position,
                               const engine::math::Vector2& size,
                               const engine::renderer::sprites::TextureAtlas& atlas,
                               const std::string& region_name, const SpriteDrawParams& params,
                               float z_index, std::uint16_t layer,
                               engine::renderer::hal::BlendMode blend_mode,
                               const std::shared_ptr<Material2D>& material) {
  const engine::renderer::sprites::SpriteRegion* region = atlas.GetRegion(region_name);
  const auto& tex = atlas.GetTexture();
  if (region == nullptr || !tex) {
    return;
  }
  SpriteDrawParams resolved = params;
  resolved.uv_min = region->uv_min;
  resolved.uv_max = region->uv_max;
  SubmitTexturedQuad(position, size, tex, resolved, z_index, layer, blend_mode, material);
}

void RenderQueue::Sort() {
  std::stable_sort(commands_.begin(), commands_.end(),
                   [](const RenderCommandItem& a, const RenderCommandItem& b) {
                     return std::tie(a.layer, a.z_index) < std::tie(b.layer, b.z_index);
                   });
}

void RenderQueue::Flush(const engine::math::Matrix4& view_projection) {
  if (commands_.empty()) {
    return;
  }

  Sort();

  PrimitiveRenderer::BeginBatch(view_projection);

  const Material2D* active_material = nullptr;
  engine::renderer::hal::BlendMode active_blend = PrimitiveRenderer::GetBlendMode();

  for (const auto& cmd : commands_) {
    if (cmd.material.get() != active_material) {
      PrimitiveRenderer::SetMaterial(cmd.material);
      active_material = cmd.material.get();
    }
    if (cmd.blend_mode != active_blend) {
      PrimitiveRenderer::SetBlendMode(cmd.blend_mode);
      active_blend = cmd.blend_mode;
    }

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

  if (active_material != nullptr) {
    PrimitiveRenderer::ResetMaterial();
  }
  if (active_blend != engine::renderer::hal::BlendMode::kAlpha) {
    PrimitiveRenderer::SetBlendMode(engine::renderer::hal::BlendMode::kAlpha);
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

}  // namespace engine::renderer::draw2d
