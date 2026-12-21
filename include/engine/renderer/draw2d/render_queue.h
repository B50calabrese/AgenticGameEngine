#ifndef ENGINE_RENDERER_DRAW2D_RENDER_QUEUE_H_
#define ENGINE_RENDERER_DRAW2D_RENDER_QUEUE_H_

#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/texture_atlas.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::renderer::draw2d {

/**
 * @brief Layered and Z-sorted 2D render submission queue with state batching.
 *
 * Collects draw commands with arbitrary submission order, sorts them stably by
 * (layer, z_index), batches Material2D and BlendMode transitions, and flushes
 * them through PrimitiveRenderer.
 */
class RenderQueue {
 public:
  struct RenderCommandItem {
    engine::math::Vector2 position;
    engine::math::Vector2 size;
    Color color;
    std::shared_ptr<engine::renderer::hal::Texture2D> texture;
    float z_index = 0.0f;
    float rotation_radians = 0.0f;
    bool has_sprite_params = false;
    SpriteDrawParams sprite_params;
    std::uint16_t layer = 0;
    engine::renderer::hal::BlendMode blend_mode = engine::renderer::hal::BlendMode::kAlpha;
    std::shared_ptr<Material2D> material;
  };

  void SubmitQuad(
      const engine::math::Vector2& position, const engine::math::Vector2& size, const Color& color,
      float z_index = 0.0f, float rotation_radians = 0.0f, std::uint16_t layer = 0,
      engine::renderer::hal::BlendMode blend_mode = engine::renderer::hal::BlendMode::kAlpha,
      const std::shared_ptr<Material2D>& material = nullptr);

  void SubmitTexturedQuad(
      const engine::math::Vector2& position, const engine::math::Vector2& size,
      const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
      const Color& tint = Color::White(), float z_index = 0.0f, float rotation_radians = 0.0f,
      std::uint16_t layer = 0,
      engine::renderer::hal::BlendMode blend_mode = engine::renderer::hal::BlendMode::kAlpha,
      const std::shared_ptr<Material2D>& material = nullptr);

  void SubmitTexturedQuad(
      const engine::math::Vector2& position, const engine::math::Vector2& size,
      const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
      const SpriteDrawParams& params, float z_index = 0.0f, std::uint16_t layer = 0,
      engine::renderer::hal::BlendMode blend_mode = engine::renderer::hal::BlendMode::kAlpha,
      const std::shared_ptr<Material2D>& material = nullptr);

  void SubmitRegion(
      const engine::math::Vector2& position, const engine::math::Vector2& size,
      const engine::renderer::sprites::TextureAtlas& atlas, const std::string& region_name,
      const SpriteDrawParams& params = {}, float z_index = 0.0f, std::uint16_t layer = 0,
      engine::renderer::hal::BlendMode blend_mode = engine::renderer::hal::BlendMode::kAlpha,
      const std::shared_ptr<Material2D>& material = nullptr);

  /**
   * @brief Sorts queued commands stably by (layer, z_index).
   */
  void Sort();

  /**
   * @brief Sorts queued commands by (layer, z_index), batches material/blend
   * state switches, and flushes them to PrimitiveRenderer.
   */
  void Flush(const engine::math::Matrix4& view_projection);

  void Clear();
  std::size_t GetCommandCount() const {
    return commands_.size();
  }
  const std::vector<RenderCommandItem>& GetCommands() const {
    return commands_;
  }

  /**
   * @brief Computes a Y-sorted `z_index` inside a band (`band_base - foot_y * band_scale`)
   * so lower `foot_y` draws in front in bottom-left Y-up coordinates.
   */
  static float ComputeYSortZ(float foot_y, float band_base = 0.0f, float band_scale = 0.0001f);

  /**
   * @brief Computes parallax draw position relative to `camera_position`.
   */
  static engine::math::Vector2 ComputeParallaxPosition(const engine::math::Vector2& base_position,
                                                       const engine::math::Vector2& camera_position,
                                                       const engine::math::Vector2& scroll_factor);

 private:
  std::vector<RenderCommandItem> commands_;
};

}  // namespace engine::renderer::draw2d

#endif  // ENGINE_RENDERER_DRAW2D_RENDER_QUEUE_H_
