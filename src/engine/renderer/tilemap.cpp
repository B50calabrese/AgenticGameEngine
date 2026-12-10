#include "engine/renderer/tilemap.h"

#include "engine/renderer/primitive_renderer.h"

namespace engine::renderer {

std::vector<TileColliderRect> BakeTilemapColliders(const Tilemap& map,
                                                   const engine::math::Vector2& origin) {
  std::vector<TileColliderRect> result;
  if (map.width <= 0 || map.height <= 0 || map.tiles.empty() || map.tile_size <= 0.0f) {
    return result;
  }

  std::vector<bool> visited(static_cast<std::size_t>(map.width * map.height), false);
  auto idx = [&](int x, int y) -> std::size_t {
    return static_cast<std::size_t>(y * map.width + x);
  };

  for (int y = 0; y < map.height; ++y) {
    for (int x = 0; x < map.width; ++x) {
      if (visited[idx(x, y)] || !map.IsSolid(x, y)) {
        continue;
      }

      // 1. Expand horizontally as far as possible
      int run_w = 1;
      while (x + run_w < map.width && !visited[idx(x + run_w, y)] && map.IsSolid(x + run_w, y)) {
        ++run_w;
      }

      // 2. Expand vertically while the entire horizontal run stays solid & unvisited
      int run_h = 1;
      bool can_expand = true;
      while (y + run_h < map.height && can_expand) {
        for (int dx = 0; dx < run_w; ++dx) {
          if (visited[idx(x + dx, y + run_h)] || !map.IsSolid(x + dx, y + run_h)) {
            can_expand = false;
            break;
          }
        }
        if (can_expand) {
          ++run_h;
        }
      }

      for (int dy = 0; dy < run_h; ++dy) {
        for (int dx = 0; dx < run_w; ++dx) {
          visited[idx(x + dx, y + dy)] = true;
        }
      }

      result.push_back({origin.x + static_cast<float>(x) * map.tile_size,
                        origin.y + static_cast<float>(y) * map.tile_size,
                        static_cast<float>(run_w) * map.tile_size,
                        static_cast<float>(run_h) * map.tile_size});
    }
  }

  return result;
}

void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin) {
  if (map.width <= 0 || map.height <= 0 || map.tiles.empty() || map.tile_size <= 0.0f) {
    return;
  }

  const bool use_texture =
      map.tileset && map.tileset->IsLoaded() && map.tileset_columns > 0 && map.tileset_rows > 0;
  const float inv_cols = use_texture ? (1.0f / static_cast<float>(map.tileset_columns)) : 1.0f;
  const float inv_rows = use_texture ? (1.0f / static_cast<float>(map.tileset_rows)) : 1.0f;

  for (int y = 0; y < map.height; ++y) {
    for (int x = 0; x < map.width; ++x) {
      const int id = map.GetTile(x, y);
      if (id < 0) {
        continue;
      }
      const float wx = origin.x + static_cast<float>(x) * map.tile_size;
      const float wy = origin.y + static_cast<float>(y) * map.tile_size;

      if (use_texture) {
        const int col = id % map.tileset_columns;
        const int row = id / map.tileset_columns;
        const engine::math::Vector2 uv_min(static_cast<float>(col) * inv_cols,
                                           static_cast<float>(row) * inv_rows);
        const engine::math::Vector2 uv_max(uv_min.x + inv_cols, uv_min.y + inv_rows);
        PrimitiveRenderer::DrawTexturedQuad(engine::math::Vector2(wx, wy),
                                            engine::math::Vector2(map.tile_size, map.tile_size),
                                            map.tileset, uv_min, uv_max, 0.0f, Color::White());
      } else {
        Color col(0.35f, 0.42f, 0.52f, 1.0f);
        auto it = map.tile_colors.find(id);
        if (it != map.tile_colors.end()) {
          col = it->second;
        }
        PrimitiveRenderer::DrawQuad(wx, wy, map.tile_size - 1.0f, map.tile_size - 1.0f, col);
      }
    }
  }
}

std::vector<TileColliderRect> TilemapSystem::BakeMergedColliders(
    const Tilemap& map, const engine::math::Vector2& origin) {
  return BakeTilemapColliders(map, origin);
}

void TilemapSystem::Render(const Tilemap& map, const engine::math::Vector2& origin) {
  RenderTilemap(map, origin);
}

}  // namespace engine::renderer
