#ifndef ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_RENDERER_H_
#define ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_RENDERER_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/render_queue.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/composite_sprite.h"
#include "engine/renderer/sprites/socket_rig.h"
#include "engine/renderer/sprites/visual_catalog.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::renderer::sprites {

/**
 * @brief Lightweight animation frame event emitted by AdvanceCompositeAnimation().
 */
struct CompositeAnimEvent {
  std::uint16_t clip_id = 0;
  std::uint16_t frame_index = 0;
  const char* event_name = nullptr;
};

/**
 * @brief Renderer-agnostic quad output emitted by BuildCompositeDrawList().
 *
 * Designed for zero-allocation caller-owned vector reuse and downstream batching,
 * palette shader routing (`palette_id`), and atomic 64-bit depth sorting (`sort_key`).
 */
struct CompositeQuad {
  std::uint64_t sort_key = 0;
  std::uint32_t texture_id = 0;
  std::shared_ptr<engine::renderer::hal::Texture2D> texture;
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 size{0.0f, 0.0f};
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  engine::math::Vector2 pivot{0.5f, 0.5f};
  float rotation_radians = 0.0f;
  engine::renderer::draw2d::Color tint = engine::renderer::draw2d::Color::White();
  std::uint16_t palette_id = 0;
  bool flip_x = false;
  bool flip_y = false;
  std::uint8_t layer_index = 0;
  std::uint8_t sub_layer = 0;
};

/**
 * @brief Resolved origin-relative transform for a non-visual gameplay or VFX socket.
 */
struct SocketTransform {
  engine::math::Vector2 position{0.0f, 0.0f};
  float rotation_deg = 0.0f;
  bool visible = false;
};

/**
 * @brief Packs quantized scene depth and sub-layer priority into an atomic 64-bit sort key.
 *
 * Higher `depth` and higher `sub_layer` produce larger keys so ascending sort
 * draws strictly back-to-front without inter-sprite layer interleaving.
 */
std::uint64_t PackCompositeSortKey(float depth, std::uint8_t sub_layer);

/**
 * @brief Advances animation timing and frame events for a standalone CompositeSprite.
 */
void AdvanceCompositeAnimation(CompositeSprite* sprite, const RigRegistry& rigs, float dt,
                               std::vector<CompositeAnimEvent>* out_events = nullptr);

/**
 * @brief Appends sorted CompositeQuad draw entries for `sprite` into `*out_quads`.
 *
 * Reuses existing capacity in `*out_quads` with zero heap allocations when reserved.
 * Returns the number of quads appended.
 */
std::size_t BuildCompositeDrawList(const CompositeSprite& sprite, const RigRegistry& rigs,
                                   const VisualCatalog& catalog,
                                   const engine::math::Vector2& origin_pos, float depth,
                                   float scale, std::vector<CompositeQuad>* out_quads);

/**
 * @brief Submits previously built CompositeQuad entries to RenderQueue or directly
 * into PrimitiveRenderer if `queue == nullptr`.
 */
void SubmitCompositeQuads(const std::vector<CompositeQuad>& quads,
                          engine::renderer::draw2d::RenderQueue* queue = nullptr);

/**
 * @brief Convenience wrapper clearing `*scratch_quads`, building quads, and submitting them.
 */
void SubmitCompositeSprite(const CompositeSprite& sprite, const RigRegistry& rigs,
                           const VisualCatalog& catalog, const engine::math::Vector2& origin_pos,
                           float depth, float scale, std::vector<CompositeQuad>* scratch_quads,
                           engine::renderer::draw2d::RenderQueue* queue = nullptr);

/**
 * @brief Computes the current scene position and angle of a gameplay/VFX socket.
 */
SocketTransform QuerySocketTransform(const CompositeSprite& sprite, const RigRegistry& rigs,
                                     std::uint16_t socket_id,
                                     const engine::math::Vector2& origin_pos, float scale = 1.0f);

/**
 * @brief Name-based convenience helper around QuerySocketTransform().
 */
SocketTransform QuerySocketTransformByName(const CompositeSprite& sprite, const RigRegistry& rigs,
                                           const std::string& socket_name,
                                           const engine::math::Vector2& origin_pos,
                                           float scale = 1.0f);

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_RENDERER_H_
