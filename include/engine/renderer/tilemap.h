#ifndef ENGINE_RENDERER_TILEMAP_H_
#define ENGINE_RENDERER_TILEMAP_H_

#include "engine/math/vector2.h"
#include "engine/renderer/color.h"
#include "engine/renderer/texture.h"

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::renderer {

/**
 * @brief Axis-aligned world-space collider rectangle produced by
 * TilemapSystem::BakeMergedColliders().
 */
struct TileColliderRect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
};

/**
 * @brief Grid-based 2D tilemap component supporting UV-sliced tileset rendering
 * (or per-tile color palette fallback) and greedy AABB collider baking.
 */
struct TilemapComponent {
  int width = 0;
  int height = 0;
  float tile_size = 32.0f;
  std::vector<int> tiles;  // -1 = empty, >= 0 = tile index
  std::unordered_set<int> solid_tiles;

  std::shared_ptr<Texture2D> tileset = nullptr;
  int tileset_columns = 1;
  int tileset_rows = 1;
  std::unordered_map<int, Color> tile_colors;

  void Resize(int new_width, int new_height, int fill_tile = -1) {
    width = new_width > 0 ? new_width : 0;
    height = new_height > 0 ? new_height : 0;
    tiles.assign(static_cast<std::size_t>(width * height), fill_tile);
  }

  void SetTile(int x, int y, int tile_id) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
      return;
    }
    tiles[static_cast<std::size_t>(y * width + x)] = tile_id;
  }

  int GetTile(int x, int y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) {
      return -1;
    }
    return tiles[static_cast<std::size_t>(y * width + x)];
  }

  bool IsSolid(int x, int y) const {
    const int id = GetTile(x, y);
    return id >= 0 && solid_tiles.find(id) != solid_tiles.end();
  }
};

/**
 * @brief Batched rendering and greedy collider baking for TilemapComponent.
 */
class TilemapSystem {
 public:
  /**
   * @brief Merges adjacent solid tiles horizontally and vertically into minimal
   * world-space AABB rectangles.
   */
  static std::vector<TileColliderRect> BakeMergedColliders(const TilemapComponent& map,
                                                           const engine::math::Vector2& origin = {
                                                               0.0f, 0.0f});

  /**
   * @brief Renders all non-empty tiles in a single PrimitiveRenderer batch.
   */
  static void Render(const TilemapComponent& map,
                     const engine::math::Vector2& origin = {0.0f, 0.0f});
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TILEMAP_H_
