#include "engine/renderer/tilemap.h"

#include "engine/renderer/primitive_renderer.h"

namespace engine::renderer {

void Tilemap::ApplyTileset(const Tileset& def) {
  tileset_def = std::make_shared<Tileset>(def);
  ApplyTileset(tileset_def);
}

void Tilemap::ApplyTileset(const std::shared_ptr<Tileset>& def) {
  tileset_def = def;
  if (!def) {
    return;
  }

  if (def->tile_size > 0.0f) {
    tile_size = def->tile_size;
  }
  if (def->columns > 0) {
    tileset_columns = def->columns;
  }
  if (def->rows > 0) {
    tileset_rows = def->rows;
  }
  if (def->texture != nullptr) {
    tileset = def->texture;
  }

  solid_tiles.clear();
  tile_colors.clear();
  for (const auto& [tile_id, meta] : def->metadata) {
    if (meta.solid) {
      solid_tiles.insert(tile_id);
    }
    if (meta.has_color) {
      tile_colors[tile_id] = meta.tint;
    }
  }
}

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

  const bool has_tileset_def =
      map.tileset_def != nullptr && map.tileset_def->columns > 0 && map.tileset_def->rows > 0;
  std::shared_ptr<Texture2D> active_texture = map.tileset;
  if (!active_texture && has_tileset_def) {
    active_texture = map.tileset_def->texture;
  }
  const int cols = has_tileset_def ? map.tileset_def->columns : map.tileset_columns;
  const int rows = has_tileset_def ? map.tileset_def->rows : map.tileset_rows;
  const bool use_texture = active_texture && active_texture->IsLoaded() && cols > 0 && rows > 0;
  const float inv_cols = use_texture ? (1.0f / static_cast<float>(cols)) : 1.0f;
  const float inv_rows = use_texture ? (1.0f / static_cast<float>(rows)) : 1.0f;

  for (int y = 0; y < map.height; ++y) {
    for (int x = 0; x < map.width; ++x) {
      const int id = map.GetTile(x, y);
      if (id < 0) {
        continue;
      }
      const float wx = origin.x + static_cast<float>(x) * map.tile_size;
      const float wy = origin.y + static_cast<float>(y) * map.tile_size;

      if (use_texture) {
        engine::math::Vector2 uv_min;
        engine::math::Vector2 uv_max;
        if (!has_tileset_def || !map.tileset_def->ComputeTileUV(id, &uv_min, &uv_max)) {
          const int col = id % cols;
          const int row = id / cols;
          uv_min = {static_cast<float>(col) * inv_cols, static_cast<float>(row) * inv_rows};
          uv_max = {uv_min.x + inv_cols, uv_min.y + inv_rows};
        }
        Color tint = Color::White();
        if (has_tileset_def) {
          if (const TileMetadata* meta = map.tileset_def->TryGetMetadata(id);
              meta != nullptr && meta->has_color) {
            tint = meta->tint;
          }
        }
        PrimitiveRenderer::DrawTexturedQuad(engine::math::Vector2(wx, wy),
                                            engine::math::Vector2(map.tile_size, map.tile_size),
                                            active_texture, uv_min, uv_max, 0.0f, tint);
      } else {
        Color col(0.35f, 0.42f, 0.52f, 1.0f);
        auto it = map.tile_colors.find(id);
        if (it != map.tile_colors.end()) {
          col = it->second;
        } else if (has_tileset_def) {
          map.tileset_def->GetTileColor(id, &col);
        }
        PrimitiveRenderer::DrawQuad(wx, wy, map.tile_size - 1.0f, map.tile_size - 1.0f, col);
      }
    }
  }
}

std::uint8_t ComputeCardinalMask(const Tilemap& map, int x, int y, int match_tile_id) {
  std::uint8_t mask = AutotileMask::kNone;
  if (map.GetTile(x, y + 1) == match_tile_id) {
    mask |= AutotileMask::kNorth;
  }
  if (map.GetTile(x + 1, y) == match_tile_id) {
    mask |= AutotileMask::kEast;
  }
  if (map.GetTile(x, y - 1) == match_tile_id) {
    mask |= AutotileMask::kSouth;
  }
  if (map.GetTile(x - 1, y) == match_tile_id) {
    mask |= AutotileMask::kWest;
  }
  return mask;
}

std::size_t ApplyAutotiling(Tilemap* map, const Tileset& tileset) {
  if (map == nullptr || map->width <= 0 || map->height <= 0 || map->tiles.empty() ||
      tileset.autotile_rules.empty()) {
    return 0;
  }

  // Evaluate neighbors from a snapshot so replacements earlier in the scan
  // do not alter neighbor masks computed for adjacent cells.
  const std::vector<int> snapshot = map->tiles;
  auto snapshot_tile = [&](int x, int y) -> int {
    if (!map->InBounds(x, y)) {
      return -1;
    }
    return snapshot[static_cast<std::size_t>(y * map->width + x)];
  };

  std::size_t modified = 0;
  for (int y = 0; y < map->height; ++y) {
    for (int x = 0; x < map->width; ++x) {
      const int base_id = snapshot_tile(x, y);
      if (base_id < 0 || tileset.autotile_rules.find(base_id) == tileset.autotile_rules.end()) {
        continue;
      }
      std::uint8_t mask = AutotileMask::kNone;
      if (snapshot_tile(x, y + 1) == base_id) {
        mask |= AutotileMask::kNorth;
      }
      if (snapshot_tile(x + 1, y) == base_id) {
        mask |= AutotileMask::kEast;
      }
      if (snapshot_tile(x, y - 1) == base_id) {
        mask |= AutotileMask::kSouth;
      }
      if (snapshot_tile(x - 1, y) == base_id) {
        mask |= AutotileMask::kWest;
      }

      const int resolved = tileset.ResolveAutotile(base_id, mask);
      if (resolved != base_id) {
        map->SetTile(x, y, resolved);
        ++modified;
      }
    }
  }

  return modified;
}

std::vector<TileColliderRect> TilemapSystem::BakeMergedColliders(
    const Tilemap& map, const engine::math::Vector2& origin) {
  return BakeTilemapColliders(map, origin);
}

void TilemapSystem::Render(const Tilemap& map, const engine::math::Vector2& origin) {
  RenderTilemap(map, origin);
}

}  // namespace engine::renderer
