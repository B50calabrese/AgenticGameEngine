#ifndef ENGINE_RENDERER_TILEMAP_TILESET_H_
#define ENGINE_RENDERER_TILEMAP_TILESET_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/texture.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace engine::renderer::tilemap {

/**
 * @brief Collision shape category assigned to an individual tileset entry.
 */
enum class TileCollisionShape {
  kNone = 0,
  kFullBox,
  kOneWayTop,
  kCustomBox,
};

/**
 * @brief Bitmask flags describing per-tile gameplay and collision semantics.
 */
namespace TileFlagBits {
inline constexpr std::uint32_t kNone = 0u;
inline constexpr std::uint32_t kSolid = 1u << 0;
inline constexpr std::uint32_t kOneWay = 1u << 1;
inline constexpr std::uint32_t kHazard = 1u << 2;
inline constexpr std::uint32_t kTrigger = 1u << 3;
inline constexpr std::uint32_t kClimbable = 1u << 4;
}  // namespace TileFlagBits

/**
 * @brief Per-tile gameplay, collision, and visual metadata stored in a Tileset.
 */
struct TileMetadata {
  std::string name;
  bool solid = false;
  std::uint32_t flags = TileFlagBits::kNone;
  std::uint32_t collision_layer = 0x00000001u;
  std::uint32_t collision_mask = 0xFFFFFFFFu;
  TileCollisionShape collision_shape = TileCollisionShape::kFullBox;
  engine::math::Vector2 collider_offset{0.0f, 0.0f};
  engine::math::Vector2 collider_size{0.0f, 0.0f};
  engine::renderer::draw2d::Color tint = engine::renderer::draw2d::Color::White();
  bool has_color = false;
};

/**
 * @brief 4-bit cardinal neighbor bitmask constants for autotiling.
 *
 * Uses bottom-left grid orientation matching Tilemap: North is `y + 1`,
 * East is `x + 1`, South is `y - 1`, and West is `x - 1`.
 */
namespace AutotileMask {
inline constexpr std::uint8_t kNone = 0u;
inline constexpr std::uint8_t kNorth = 1u << 0;
inline constexpr std::uint8_t kEast = 1u << 1;
inline constexpr std::uint8_t kSouth = 1u << 2;
inline constexpr std::uint8_t kWest = 1u << 3;
inline constexpr std::uint8_t kAll = kNorth | kEast | kSouth | kWest;
}  // namespace AutotileMask

/**
 * @brief Maps 4-bit cardinal neighbor masks to resolved variant tile indices.
 */
struct AutotileRule {
  int base_tile = -1;
  int default_tile = -1;
  std::unordered_map<std::uint8_t, int> mask_to_tile;
};

/**
 * @brief Reusable 2D tileset definition providing atlas UV slicing, per-tile
 * metadata lookup, and 4-bit cardinal autotile rule resolution.
 */
struct Tileset {
  std::string name;
  std::string texture_path;
  std::shared_ptr<engine::renderer::hal::Texture2D> texture = nullptr;

  float tile_size = 32.0f;
  float tile_width = 32.0f;
  float tile_height = 32.0f;
  int columns = 1;
  int rows = 1;
  int margin = 0;
  int spacing = 0;
  std::uint32_t texture_width = 0;
  std::uint32_t texture_height = 0;
  bool half_texel_inset = false;
  bool top_to_bottom_rows = false;

  std::unordered_map<int, TileMetadata> metadata;
  std::unordered_map<int, AutotileRule> autotile_rules;

  int GetTileCount() const;
  bool IsValidCell(int col, int row) const;
  bool IsValidTile(int tile_id) const;
  bool TileIdToGrid(int tile_id, int* out_col, int* out_row) const;
  int GridToTileId(int col, int row) const;

  bool ComputeTileUV(int tile_id, engine::math::Vector2* out_uv_min,
                     engine::math::Vector2* out_uv_max) const;
  bool ComputeTileUV(int col, int row, engine::math::Vector2* out_uv_min,
                     engine::math::Vector2* out_uv_max) const;

  void SetMetadata(int tile_id, const TileMetadata& meta);
  const TileMetadata* TryGetMetadata(int tile_id) const;
  bool IsSolid(int tile_id) const;
  bool GetTileColor(int tile_id, engine::renderer::draw2d::Color* out_color) const;

  void SetAutotileRule(int base_tile, const AutotileRule& rule);
  int ResolveAutotile(int base_tile, std::uint8_t cardinal_mask) const;
};

}  // namespace engine::renderer::tilemap

#endif  // ENGINE_RENDERER_TILEMAP_TILESET_H_
