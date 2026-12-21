#ifndef ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_H_
#define ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_H_

#include "engine/renderer/draw2d/color.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace engine::renderer::sprites {

inline constexpr std::size_t kMaxCompositeLayers = 16;
inline constexpr std::uint16_t kInvalidRigId = 0;
inline constexpr std::uint32_t kInvalidVisualId = 0;
inline constexpr std::uint32_t kInvalidAtlasRegionId = 0;
inline constexpr std::uint16_t kInvalidSocketId = 0xFFFFu;
inline constexpr std::uint8_t kInvalidLayerIndex = 0xFFu;
inline constexpr std::int8_t kMinZBias = -16;
inline constexpr std::int8_t kMaxZBias = 16;

/**
 * @brief Binding behavior for a single slot on a CompositeSprite.
 */
enum class SlotBindingMode : std::uint8_t {
  kEmpty = 0,
  kSyncedSheet = 1,
  kSocketSprite = 2,
};

/**
 * @brief Plain-data state for one equipment or overlay slot on a CompositeSprite.
 */
struct LayerSlot {
  SlotBindingMode mode = SlotBindingMode::kEmpty;
  std::uint32_t visual_id = kInvalidVisualId;
  std::uint32_t texture_id = 0;
  std::uint32_t region_id = kInvalidAtlasRegionId;
  std::uint16_t socket_id = kInvalidSocketId;
  std::uint16_t palette_id = 0;
  std::int8_t z_bias = 0;
  engine::renderer::draw2d::Color tint = engine::renderer::draw2d::Color::White();
  bool visible = true;
};

/**
 * @brief ECS-agnostic, trivially copyable layered composite sprite state.
 */
struct CompositeSprite {
  std::array<LayerSlot, kMaxCompositeLayers> layers{};
  std::uint16_t rig_id = kInvalidRigId;
  std::uint16_t clip_id = 0;
  std::uint16_t facing_idx = 0;
  std::uint16_t frame_index = 0;
  float frame_timer = 0.0f;
  float playback_speed = 1.0f;
  bool mirror_x = false;
  bool loop = true;
  bool finished = false;
};

static_assert(std::is_trivially_copyable<CompositeSprite>::value,
              "CompositeSprite must remain trivially copyable value data.");

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_COMPOSITE_SPRITE_H_
