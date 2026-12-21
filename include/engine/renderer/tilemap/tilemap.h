#ifndef ENGINE_RENDERER_TILEMAP_TILEMAP_H_
#define ENGINE_RENDERER_TILEMAP_TILEMAP_H_

#include "engine/math/astar_2d.h"
#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/tilemap/tileset.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::renderer::tilemap {

/**
 * @brief Axis-aligned world-space collider rectangle produced by
 * BakeTilemapColliders() / TilemapSystem::BakeMergedColliders().
 */
struct TileColliderRect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
  std::uint32_t collision_layer = 0x00000001u;
  std::uint32_t collision_mask = 0xFFFFFFFFu;
  std::uint32_t flags = TileFlagBits::kSolid;
  TileCollisionShape collision_shape = TileCollisionShape::kFullBox;
  bool is_trigger = false;
};

/**
 * @brief Named tilemap layer with independent Z-order, offset, visibility, and
 * collision filtering for multi-layer levels (ground, props, overhead, hazards).
 */
struct TileLayer {
  std::string name;
  std::vector<int> tiles;
  engine::math::Vector2 offset{0.0f, 0.0f};
  float z_order = 0.0f;
  bool visible = true;
  bool collidable = true;
  std::uint32_t collision_layer = 0x00000001u;
  std::uint32_t collision_mask = 0xFFFFFFFFu;
};

/**
 * @brief Standalone grid-based 2D tilemap value type supporting UV-sliced
 * tileset rendering (or per-tile color palette fallback), coordinate conversion,
 * and greedy AABB collider baking.
 *
 * For ECS entity attachment and automatic collider entity synchronization, use
 * `engine::ecs::TilemapComponent` and `engine::ecs::TilemapSystem`.
 */
struct Tilemap {
  int width = 0;
  int height = 0;
  float tile_size = 32.0f;
  std::vector<int> tiles;  // -1 = empty, >= 0 = tile index
  std::unordered_set<int> solid_tiles;

  std::shared_ptr<engine::renderer::hal::Texture2D> tileset = nullptr;
  int tileset_columns = 1;
  int tileset_rows = 1;
  std::unordered_map<int, engine::renderer::draw2d::Color> tile_colors;
  std::unordered_map<int, std::uint32_t> tile_flags;
  std::shared_ptr<Tileset> tileset_def = nullptr;
  std::vector<TileLayer> layers;

  /**
   * @brief Synchronizes texture, atlas grid dimensions, `tile_size`,
   * `solid_tiles`, `tile_flags`, and `tile_colors` from a loaded Tileset.
   */
  void ApplyTileset(const Tileset& def);
  void ApplyTileset(const std::shared_ptr<Tileset>& def);

  bool InBounds(int x, int y) const {
    return x >= 0 && y >= 0 && x < width && y < height;
  }

  void Resize(int new_width, int new_height, int fill_tile = -1) {
    width = new_width > 0 ? new_width : 0;
    height = new_height > 0 ? new_height : 0;
    const std::size_t cell_count = static_cast<std::size_t>(width * height);
    tiles.assign(cell_count, fill_tile);
    for (auto& layer : layers) {
      layer.tiles.assign(cell_count, fill_tile);
    }
  }

  std::size_t AddLayer(const std::string& name, float z_order = 0.0f, bool collidable = true,
                       int fill_tile = -1);
  TileLayer* GetLayer(std::size_t index);
  const TileLayer* GetLayer(std::size_t index) const;
  void SetLayerTile(std::size_t layer_index, int x, int y, int tile_id);
  int GetLayerTile(std::size_t layer_index, int x, int y) const;
  std::uint32_t GetTileFlags(int tile_id) const;
  bool HasTileFlag(int x, int y, std::uint32_t flag_bit) const;

  void Fill(int tile_id) {
    std::fill(tiles.begin(), tiles.end(), tile_id);
  }

  void Clear() {
    Fill(-1);
  }

  void SetTile(int x, int y, int tile_id) {
    if (!InBounds(x, y)) {
      return;
    }
    tiles[static_cast<std::size_t>(y * width + x)] = tile_id;
  }

  int GetTile(int x, int y) const {
    if (!InBounds(x, y)) {
      return -1;
    }
    return tiles[static_cast<std::size_t>(y * width + x)];
  }

  bool TryGetTile(int x, int y, int* out_tile) const {
    if (!InBounds(x, y)) {
      return false;
    }
    if (out_tile != nullptr) {
      *out_tile = tiles[static_cast<std::size_t>(y * width + x)];
    }
    return true;
  }

  bool IsSolid(int x, int y) const {
    const int id = GetTile(x, y);
    return id >= 0 && solid_tiles.find(id) != solid_tiles.end();
  }

  /**
   * @brief Converts a world-space point into integer tile coordinates `(out_x, out_y)`.
   * @return True if the resulting tile cell is within `[0..width, 0..height)`.
   */
  bool WorldToTile(const engine::math::Vector2& world_pos, const engine::math::Vector2& origin,
                   int* out_x, int* out_y) const {
    if (tile_size <= 0.0f) {
      return false;
    }
    const int tx = static_cast<int>(std::floor((world_pos.x - origin.x) / tile_size));
    const int ty = static_cast<int>(std::floor((world_pos.y - origin.y) / tile_size));
    if (out_x != nullptr) {
      *out_x = tx;
    }
    if (out_y != nullptr) {
      *out_y = ty;
    }
    return InBounds(tx, ty);
  }

  /**
   * @brief Returns the bottom-left world-space position of tile `(x, y)`.
   */
  engine::math::Vector2 TileToWorld(int x, int y,
                                    const engine::math::Vector2& origin = {0.0f, 0.0f}) const {
    return {origin.x + static_cast<float>(x) * tile_size,
            origin.y + static_cast<float>(y) * tile_size};
  }

  engine::math::Vector2 GetWorldSize() const {
    return {static_cast<float>(width) * tile_size, static_cast<float>(height) * tile_size};
  }
};

// Compatibility alias for standalone grid code; prefer `engine::renderer::Tilemap`
// for standalone grids or `engine::ecs::TilemapComponent` for ECS entities.
using TilemapComponent
    [[deprecated("Use Tilemap or engine::ecs::TilemapComponent (removed in 0.3.0)")]] = Tilemap;

/**
 * @brief Merges adjacent solid tiles horizontally and vertically into minimal
 * world-space AABB rectangles.
 */
std::vector<TileColliderRect> BakeTilemapColliders(const Tilemap& map,
                                                   const engine::math::Vector2& origin = {0.0f,
                                                                                          0.0f});

/**
 * @brief Half-open tile index range `[min_x, max_x) x [min_y, max_y)`.
 */
struct TileRange2D {
  int min_x = 0;
  int max_x = 0;
  int min_y = 0;
  int max_y = 0;
};

/**
 * @brief Computes clamped tile grid cell bounds overlapping `[view_min, view_max]`.
 */
TileRange2D ComputeVisibleTileRange(const Tilemap& map, const engine::math::Vector2& origin,
                                    const engine::math::Vector2& view_min,
                                    const engine::math::Vector2& view_max);

/**
 * @brief Renders all non-empty tiles in a single PrimitiveRenderer batch.
 */
void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin = {0.0f, 0.0f});

/**
 * @brief Renders only non-empty tiles overlapping `[view_min, view_max]` (camera frustum culling).
 */
void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin,
                   const engine::math::Vector2& view_min, const engine::math::Vector2& view_max);

/**
 * @brief Computes the 4-bit AutotileMask for cell `(x, y)` by checking
 * North (`y + 1`), East (`x + 1`), South (`y - 1`), and West (`x - 1`)
 * neighbors matching `match_tile_id`.
 */
std::uint8_t ComputeCardinalMask(const Tilemap& map, int x, int y, int match_tile_id);

/**
 * @brief Resolves all cells matching base tiles in `tileset.autotile_rules`
 * using a snapshot of the initial tile grid so neighbor updates do not cascade.
 * @return Number of tile cells modified.
 */
std::size_t ApplyAutotiling(Tilemap* map, const Tileset& tileset);

/**
 * @brief Populates an AStarGrid2D from `map`'s solid tiles (`solid_tiles` /
 * `TileFlagBits::kSolid`).
 */
void BuildAStarGridFromTilemap(const Tilemap& map, engine::math::AStarGrid2D* out_grid);

/**
 * @brief Compatibility wrapper around BakeTilemapColliders() and RenderTilemap().
 * Prefer the free functions above for standalone Tilemaps or `engine::ecs::TilemapSystem`
 * for ECS Registry-driven rendering and collider syncing.
 */
class TilemapSystem {
 public:
  static std::vector<TileColliderRect> BakeMergedColliders(const Tilemap& map,
                                                           const engine::math::Vector2& origin = {
                                                               0.0f, 0.0f});

  static void Render(const Tilemap& map, const engine::math::Vector2& origin = {0.0f, 0.0f});
};

}  // namespace engine::renderer::tilemap

#endif  // ENGINE_RENDERER_TILEMAP_TILEMAP_H_
