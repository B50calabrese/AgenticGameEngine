#include "engine/renderer/tilemap/tilemap.h"

#include "engine/renderer/draw2d/primitive_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace engine::renderer::tilemap {

namespace {

struct ColliderCellSpec {
  bool active = false;
  std::uint32_t layer = 0x00000001u;
  std::uint32_t mask = 0xFFFFFFFFu;
  std::uint32_t flags = TileFlagBits::kNone;
  TileCollisionShape shape = TileCollisionShape::kFullBox;
  bool is_trigger = false;
  engine::math::Vector2 custom_offset{0.0f, 0.0f};
  engine::math::Vector2 custom_size{0.0f, 0.0f};

  bool CanMergeWith(const ColliderCellSpec& other) const {
    return active && other.active && shape != TileCollisionShape::kCustomBox &&
           other.shape != TileCollisionShape::kCustomBox && layer == other.layer &&
           mask == other.mask && flags == other.flags && shape == other.shape &&
           is_trigger == other.is_trigger;
  }
};

ColliderCellSpec ResolveCellColliderSpec(const Tilemap& map, int tile_id,
                                         std::uint32_t default_layer, std::uint32_t default_mask) {
  ColliderCellSpec spec;
  if (tile_id < 0) {
    return spec;
  }

  const TileMetadata* meta =
      (map.tileset_def != nullptr) ? map.tileset_def->TryGetMetadata(tile_id) : nullptr;
  const std::uint32_t flags = map.GetTileFlags(tile_id);
  const TileCollisionShape shape =
      (meta != nullptr) ? meta->collision_shape : TileCollisionShape::kFullBox;
  const bool in_solid_set = map.solid_tiles.find(tile_id) != map.solid_tiles.end();
  const bool has_colliding_flag =
      (flags & (TileFlagBits::kSolid | TileFlagBits::kOneWay | TileFlagBits::kTrigger)) != 0u;

  if (shape == TileCollisionShape::kNone || (!in_solid_set && !has_colliding_flag)) {
    return spec;
  }

  spec.active = true;
  spec.layer = (meta != nullptr && meta->collision_layer != 0x00000001u) ? meta->collision_layer
                                                                         : default_layer;
  spec.mask = (meta != nullptr && meta->collision_mask != 0xFFFFFFFFu) ? meta->collision_mask
                                                                       : default_mask;
  spec.flags = flags;
  if (in_solid_set) {
    spec.flags |= TileFlagBits::kSolid;
  }
  spec.shape = shape;
  if (shape == TileCollisionShape::kOneWayTop) {
    spec.flags |= TileFlagBits::kOneWay;
  }
  spec.is_trigger = (spec.flags & TileFlagBits::kTrigger) != 0u &&
                    (spec.flags & (TileFlagBits::kSolid | TileFlagBits::kOneWay)) == 0u;
  if (meta != nullptr) {
    spec.custom_offset = meta->collider_offset;
    spec.custom_size = meta->collider_size;
  }
  return spec;
}

void BakeGridColliders(const Tilemap& map, const std::vector<int>& grid,
                       const engine::math::Vector2& origin, std::uint32_t default_layer,
                       std::uint32_t default_mask, std::vector<TileColliderRect>* out_rects) {
  const std::size_t expected = static_cast<std::size_t>(map.width * map.height);
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f || grid.size() < expected) {
    return;
  }

  std::vector<bool> visited(expected, false);
  auto idx = [&](int x, int y) -> std::size_t {
    return static_cast<std::size_t>(y * map.width + x);
  };

  for (int y = 0; y < map.height; ++y) {
    for (int x = 0; x < map.width; ++x) {
      if (visited[idx(x, y)]) {
        continue;
      }

      const ColliderCellSpec base_spec =
          ResolveCellColliderSpec(map, grid[idx(x, y)], default_layer, default_mask);
      if (!base_spec.active) {
        continue;
      }

      if (base_spec.shape == TileCollisionShape::kCustomBox) {
        visited[idx(x, y)] = true;
        const float box_w =
            (base_spec.custom_size.x > 0.0f) ? base_spec.custom_size.x : map.tile_size;
        const float box_h =
            (base_spec.custom_size.y > 0.0f) ? base_spec.custom_size.y : map.tile_size;
        out_rects->push_back(
            {origin.x + static_cast<float>(x) * map.tile_size + base_spec.custom_offset.x,
             origin.y + static_cast<float>(y) * map.tile_size + base_spec.custom_offset.y, box_w,
             box_h, base_spec.layer, base_spec.mask, base_spec.flags, base_spec.shape,
             base_spec.is_trigger});
        continue;
      }

      int run_w = 1;
      while (x + run_w < map.width && !visited[idx(x + run_w, y)]) {
        const ColliderCellSpec next_spec =
            ResolveCellColliderSpec(map, grid[idx(x + run_w, y)], default_layer, default_mask);
        if (!base_spec.CanMergeWith(next_spec)) {
          break;
        }
        ++run_w;
      }

      int run_h = 1;
      bool can_expand = true;
      while (y + run_h < map.height && can_expand) {
        for (int dx = 0; dx < run_w; ++dx) {
          if (visited[idx(x + dx, y + run_h)]) {
            can_expand = false;
            break;
          }
          const ColliderCellSpec row_spec = ResolveCellColliderSpec(
              map, grid[idx(x + dx, y + run_h)], default_layer, default_mask);
          if (!base_spec.CanMergeWith(row_spec)) {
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

      out_rects->push_back({origin.x + static_cast<float>(x) * map.tile_size,
                            origin.y + static_cast<float>(y) * map.tile_size,
                            static_cast<float>(run_w) * map.tile_size,
                            static_cast<float>(run_h) * map.tile_size, base_spec.layer,
                            base_spec.mask, base_spec.flags, base_spec.shape,
                            base_spec.is_trigger});
    }
  }
}

void RenderTileGrid(const Tilemap& map, const std::vector<int>& grid,
                    const engine::math::Vector2& origin, const TileRange2D& range) {
  const std::size_t expected = static_cast<std::size_t>(map.width * map.height);
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f || grid.size() < expected ||
      range.min_x >= range.max_x || range.min_y >= range.max_y) {
    return;
  }

  const bool has_tileset_def =
      map.tileset_def != nullptr && map.tileset_def->columns > 0 && map.tileset_def->rows > 0;
  std::shared_ptr<engine::renderer::hal::Texture2D> active_texture = map.tileset;
  if (!active_texture && has_tileset_def) {
    active_texture = map.tileset_def->texture;
  }
  const int cols = has_tileset_def ? map.tileset_def->columns : map.tileset_columns;
  const int rows = has_tileset_def ? map.tileset_def->rows : map.tileset_rows;
  const bool use_texture = active_texture && active_texture->IsLoaded() && cols > 0 && rows > 0;
  const float inv_cols = use_texture ? (1.0f / static_cast<float>(cols)) : 1.0f;
  const float inv_rows = use_texture ? (1.0f / static_cast<float>(rows)) : 1.0f;

  for (int y = range.min_y; y < range.max_y; ++y) {
    for (int x = range.min_x; x < range.max_x; ++x) {
      const int id = grid[static_cast<std::size_t>(y * map.width + x)];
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
        engine::renderer::draw2d::Color tint = engine::renderer::draw2d::Color::White();
        if (has_tileset_def) {
          if (const TileMetadata* meta = map.tileset_def->TryGetMetadata(id);
              meta != nullptr && meta->has_color) {
            tint = meta->tint;
          }
        }
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            engine::math::Vector2(wx, wy), engine::math::Vector2(map.tile_size, map.tile_size),
            active_texture, uv_min, uv_max, 0.0f, tint);
      } else {
        engine::renderer::draw2d::Color col(0.35f, 0.42f, 0.52f, 1.0f);
        auto it = map.tile_colors.find(id);
        if (it != map.tile_colors.end()) {
          col = it->second;
        } else if (has_tileset_def) {
          map.tileset_def->GetTileColor(id, &col);
        }
        engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(wx, wy, map.tile_size - 1.0f,
                                                              map.tile_size - 1.0f, col);
      }
    }
  }
}

std::size_t ApplyAutotilingToGrid(int width, int height, std::vector<int>* grid,
                                  const Tileset& tileset) {
  const std::size_t expected = static_cast<std::size_t>(width * height);
  if (grid == nullptr || width <= 0 || height <= 0 || grid->size() < expected ||
      tileset.autotile_rules.empty()) {
    return 0;
  }

  // Evaluate neighbors from a snapshot so replacements earlier in the scan
  // do not alter neighbor masks computed for adjacent cells.
  const std::vector<int> snapshot = *grid;
  auto snapshot_tile = [&](int x, int y) -> int {
    if (x < 0 || y < 0 || x >= width || y >= height) {
      return -1;
    }
    return snapshot[static_cast<std::size_t>(y * width + x)];
  };

  std::size_t modified = 0;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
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
        (*grid)[static_cast<std::size_t>(y * width + x)] = resolved;
        ++modified;
      }
    }
  }

  return modified;
}

}  // namespace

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
  tile_flags.clear();
  for (const auto& [tile_id, meta] : def->metadata) {
    std::uint32_t flags = meta.flags;
    if (meta.solid) {
      flags |= TileFlagBits::kSolid;
    }
    if ((flags & TileFlagBits::kSolid) != 0u) {
      solid_tiles.insert(tile_id);
    }
    if (flags != TileFlagBits::kNone) {
      tile_flags[tile_id] = flags;
    }
    if (meta.has_color) {
      tile_colors[tile_id] = meta.tint;
    }
  }
}

std::size_t Tilemap::AddLayer(const std::string& name, float z_order, bool collidable,
                              int fill_tile) {
  TileLayer layer;
  layer.name = name;
  layer.z_order = z_order;
  layer.collidable = collidable;
  if (width > 0 && height > 0) {
    layer.tiles.assign(static_cast<std::size_t>(width * height), fill_tile);
  }
  layers.push_back(std::move(layer));
  return layers.size() - 1;
}

TileLayer* Tilemap::GetLayer(std::size_t index) {
  if (index >= layers.size()) {
    return nullptr;
  }
  return &layers[index];
}

const TileLayer* Tilemap::GetLayer(std::size_t index) const {
  if (index >= layers.size()) {
    return nullptr;
  }
  return &layers[index];
}

void Tilemap::SetLayerTile(std::size_t layer_index, int x, int y, int tile_id) {
  if (layer_index >= layers.size() || !InBounds(x, y)) {
    return;
  }
  TileLayer& layer = layers[layer_index];
  const std::size_t cell_count = static_cast<std::size_t>(width * height);
  if (layer.tiles.size() != cell_count) {
    layer.tiles.resize(cell_count, -1);
  }
  layer.tiles[static_cast<std::size_t>(y * width + x)] = tile_id;
}

int Tilemap::GetLayerTile(std::size_t layer_index, int x, int y) const {
  if (layer_index >= layers.size() || !InBounds(x, y)) {
    return -1;
  }
  const TileLayer& layer = layers[layer_index];
  const std::size_t idx = static_cast<std::size_t>(y * width + x);
  if (idx >= layer.tiles.size()) {
    return -1;
  }
  return layer.tiles[idx];
}

std::uint32_t Tilemap::GetTileFlags(int tile_id) const {
  if (tile_id < 0) {
    return TileFlagBits::kNone;
  }
  std::uint32_t flags = TileFlagBits::kNone;
  auto it = tile_flags.find(tile_id);
  if (it != tile_flags.end()) {
    flags |= it->second;
  } else if (tileset_def != nullptr) {
    if (const TileMetadata* meta = tileset_def->TryGetMetadata(tile_id)) {
      flags |= meta->flags;
      if (meta->solid) {
        flags |= TileFlagBits::kSolid;
      }
    }
  }
  if (solid_tiles.find(tile_id) != solid_tiles.end()) {
    flags |= TileFlagBits::kSolid;
  }
  return flags;
}

bool Tilemap::HasTileFlag(int x, int y, std::uint32_t flag_bit) const {
  const int id = GetTile(x, y);
  return id >= 0 && (GetTileFlags(id) & flag_bit) != 0u;
}

std::vector<TileColliderRect> BakeTilemapColliders(const Tilemap& map,
                                                   const engine::math::Vector2& origin) {
  std::vector<TileColliderRect> result;
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f) {
    return result;
  }

  if (map.layers.empty()) {
    BakeGridColliders(map, map.tiles, origin, 0x00000001u, 0xFFFFFFFFu, &result);
    return result;
  }

  for (const auto& layer : map.layers) {
    if (!layer.collidable) {
      continue;
    }
    BakeGridColliders(map, layer.tiles, origin + layer.offset, layer.collision_layer,
                      layer.collision_mask, &result);
  }
  return result;
}

TileRange2D ComputeVisibleTileRange(const Tilemap& map, const engine::math::Vector2& origin,
                                    const engine::math::Vector2& view_min,
                                    const engine::math::Vector2& view_max) {
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f) {
    return {};
  }
  const float lo_x = std::min(view_min.x, view_max.x);
  const float hi_x = std::max(view_min.x, view_max.x);
  const float lo_y = std::min(view_min.y, view_max.y);
  const float hi_y = std::max(view_min.y, view_max.y);

  const int raw_min_x = static_cast<int>(std::floor((lo_x - origin.x) / map.tile_size));
  const int raw_max_x = static_cast<int>(std::ceil((hi_x - origin.x) / map.tile_size));
  const int raw_min_y = static_cast<int>(std::floor((lo_y - origin.y) / map.tile_size));
  const int raw_max_y = static_cast<int>(std::ceil((hi_y - origin.y) / map.tile_size));

  TileRange2D range;
  range.min_x = std::clamp(raw_min_x, 0, map.width);
  range.max_x = std::clamp(raw_max_x, range.min_x, map.width);
  range.min_y = std::clamp(raw_min_y, 0, map.height);
  range.max_y = std::clamp(raw_max_y, range.min_y, map.height);
  return range;
}

void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin) {
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f) {
    return;
  }
  const TileRange2D full_range{0, map.width, 0, map.height};

  if (map.layers.empty()) {
    RenderTileGrid(map, map.tiles, origin, full_range);
    return;
  }

  constexpr std::size_t kStackLayerLimit = 32;
  if (map.layers.size() <= kStackLayerLimit) {
    std::array<std::size_t, kStackLayerLimit> order{};
    const std::size_t count = map.layers.size();
    std::iota(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count), 0);
    std::stable_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count),
                     [&](std::size_t a, std::size_t b) {
                       return map.layers[a].z_order < map.layers[b].z_order;
                     });
    for (std::size_t i = 0; i < count; ++i) {
      const TileLayer& layer = map.layers[order[i]];
      if (!layer.visible) {
        continue;
      }
      RenderTileGrid(map, layer.tiles, origin + layer.offset, full_range);
    }
    return;
  }

  std::vector<std::size_t> order(map.layers.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
    return map.layers[a].z_order < map.layers[b].z_order;
  });
  for (const std::size_t idx : order) {
    const TileLayer& layer = map.layers[idx];
    if (!layer.visible) {
      continue;
    }
    RenderTileGrid(map, layer.tiles, origin + layer.offset, full_range);
  }
}

void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin,
                   const engine::math::Vector2& view_min, const engine::math::Vector2& view_max) {
  if (map.width <= 0 || map.height <= 0 || map.tile_size <= 0.0f) {
    return;
  }

  if (map.layers.empty()) {
    const TileRange2D range = ComputeVisibleTileRange(map, origin, view_min, view_max);
    RenderTileGrid(map, map.tiles, origin, range);
    return;
  }

  constexpr std::size_t kStackLayerLimit = 32;
  if (map.layers.size() <= kStackLayerLimit) {
    std::array<std::size_t, kStackLayerLimit> order{};
    const std::size_t count = map.layers.size();
    std::iota(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count), 0);
    std::stable_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count),
                     [&](std::size_t a, std::size_t b) {
                       return map.layers[a].z_order < map.layers[b].z_order;
                     });
    for (std::size_t i = 0; i < count; ++i) {
      const TileLayer& layer = map.layers[order[i]];
      if (!layer.visible) {
        continue;
      }
      const engine::math::Vector2 layer_origin = origin + layer.offset;
      const TileRange2D range = ComputeVisibleTileRange(map, layer_origin, view_min, view_max);
      RenderTileGrid(map, layer.tiles, layer_origin, range);
    }
    return;
  }

  std::vector<std::size_t> order(map.layers.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
    return map.layers[a].z_order < map.layers[b].z_order;
  });
  for (const std::size_t idx : order) {
    const TileLayer& layer = map.layers[idx];
    if (!layer.visible) {
      continue;
    }
    const engine::math::Vector2 layer_origin = origin + layer.offset;
    const TileRange2D range = ComputeVisibleTileRange(map, layer_origin, view_min, view_max);
    RenderTileGrid(map, layer.tiles, layer_origin, range);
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
  if (map == nullptr || map->width <= 0 || map->height <= 0 || tileset.autotile_rules.empty()) {
    return 0;
  }

  std::size_t modified = ApplyAutotilingToGrid(map->width, map->height, &map->tiles, tileset);
  for (auto& layer : map->layers) {
    modified += ApplyAutotilingToGrid(map->width, map->height, &layer.tiles, tileset);
  }
  return modified;
}

void BuildAStarGridFromTilemap(const Tilemap& map, engine::math::AStarGrid2D* out_grid) {
  if (out_grid == nullptr) {
    return;
  }
  out_grid->Resize(map.width, map.height);
  if (map.width <= 0 || map.height <= 0) {
    return;
  }

  auto cell_is_solid = [&](int tile_id) -> bool {
    if (tile_id < 0) {
      return false;
    }
    return map.solid_tiles.find(tile_id) != map.solid_tiles.end() ||
           (map.GetTileFlags(tile_id) & TileFlagBits::kSolid) != 0u;
  };

  if (map.layers.empty()) {
    for (int y = 0; y < map.height; ++y) {
      for (int x = 0; x < map.width; ++x) {
        if (cell_is_solid(map.GetTile(x, y))) {
          out_grid->SetSolid(x, y, true);
        }
      }
    }
    return;
  }

  for (const auto& layer : map.layers) {
    if (!layer.collidable) {
      continue;
    }
    for (int y = 0; y < map.height; ++y) {
      for (int x = 0; x < map.width; ++x) {
        const std::size_t idx = static_cast<std::size_t>(y * map.width + x);
        if (idx < layer.tiles.size() && cell_is_solid(layer.tiles[idx])) {
          out_grid->SetSolid(x, y, true);
        }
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

}  // namespace engine::renderer::tilemap
