#include "engine/renderer/tilemap/tileset.h"

namespace engine::renderer::tilemap {

int Tileset::GetTileCount() const {
  if (columns <= 0 || rows <= 0) {
    return 0;
  }
  return columns * rows;
}

bool Tileset::IsValidCell(int col, int row) const {
  if (columns <= 0 || rows <= 0) {
    return false;
  }
  return col >= 0 && row >= 0 && col < columns && row < rows;
}

bool Tileset::IsValidTile(int tile_id) const {
  if (tile_id < 0 || columns <= 0 || rows <= 0) {
    return false;
  }
  return tile_id < GetTileCount();
}

bool Tileset::TileIdToGrid(int tile_id, int* out_col, int* out_row) const {
  if (!IsValidTile(tile_id)) {
    return false;
  }
  if (out_col != nullptr) {
    *out_col = tile_id % columns;
  }
  if (out_row != nullptr) {
    *out_row = tile_id / columns;
  }
  return true;
}

int Tileset::GridToTileId(int col, int row) const {
  if (!IsValidCell(col, row)) {
    return -1;
  }
  return row * columns + col;
}

bool Tileset::ComputeTileUV(int tile_id, engine::math::Vector2* out_uv_min,
                            engine::math::Vector2* out_uv_max) const {
  int col = 0;
  int row = 0;
  if (!TileIdToGrid(tile_id, &col, &row)) {
    return false;
  }
  return ComputeTileUV(col, row, out_uv_min, out_uv_max);
}

bool Tileset::ComputeTileUV(int col, int row, engine::math::Vector2* out_uv_min,
                            engine::math::Vector2* out_uv_max) const {
  if (!IsValidCell(col, row) || tile_width <= 0.0f || tile_height <= 0.0f || margin < 0 ||
      spacing < 0) {
    return false;
  }

  float atlas_w = static_cast<float>(texture_width);
  float atlas_h = static_cast<float>(texture_height);
  if ((atlas_w <= 0.0f || atlas_h <= 0.0f) && texture != nullptr && texture->IsLoaded()) {
    if (atlas_w <= 0.0f) {
      atlas_w = static_cast<float>(texture->GetWidth());
    }
    if (atlas_h <= 0.0f) {
      atlas_h = static_cast<float>(texture->GetHeight());
    }
  }

  if (atlas_w <= 0.0f) {
    atlas_w = 2.0f * static_cast<float>(margin) + static_cast<float>(columns) * tile_width +
              static_cast<float>(columns - 1) * static_cast<float>(spacing);
  }
  if (atlas_h <= 0.0f) {
    atlas_h = 2.0f * static_cast<float>(margin) + static_cast<float>(rows) * tile_height +
              static_cast<float>(rows - 1) * static_cast<float>(spacing);
  }

  if (atlas_w <= 0.0f || atlas_h <= 0.0f) {
    return false;
  }

  const int uv_row = top_to_bottom_rows ? (rows - 1 - row) : row;
  const float px_x = static_cast<float>(margin) +
                     static_cast<float>(col) * (tile_width + static_cast<float>(spacing));
  const float px_y = static_cast<float>(margin) +
                     static_cast<float>(uv_row) * (tile_height + static_cast<float>(spacing));
  const float inset = half_texel_inset ? 0.5f : 0.0f;

  const engine::math::Vector2 uv_min((px_x + inset) / atlas_w, (px_y + inset) / atlas_h);
  const engine::math::Vector2 uv_max((px_x + tile_width - inset) / atlas_w,
                                     (px_y + tile_height - inset) / atlas_h);

  if (out_uv_min != nullptr) {
    *out_uv_min = uv_min;
  }
  if (out_uv_max != nullptr) {
    *out_uv_max = uv_max;
  }
  return true;
}

void Tileset::SetMetadata(int tile_id, const TileMetadata& meta) {
  if (tile_id < 0) {
    return;
  }
  metadata[tile_id] = meta;
}

const TileMetadata* Tileset::TryGetMetadata(int tile_id) const {
  auto it = metadata.find(tile_id);
  if (it == metadata.end()) {
    return nullptr;
  }
  return &it->second;
}

bool Tileset::IsSolid(int tile_id) const {
  const TileMetadata* meta = TryGetMetadata(tile_id);
  return meta != nullptr && (meta->solid || (meta->flags & TileFlagBits::kSolid) != 0u);
}

bool Tileset::GetTileColor(int tile_id, engine::renderer::draw2d::Color* out_color) const {
  const TileMetadata* meta = TryGetMetadata(tile_id);
  if (meta == nullptr || !meta->has_color) {
    return false;
  }
  if (out_color != nullptr) {
    *out_color = meta->tint;
  }
  return true;
}

void Tileset::SetAutotileRule(int base_tile, const AutotileRule& rule) {
  if (base_tile < 0) {
    return;
  }
  AutotileRule stored = rule;
  stored.base_tile = base_tile;
  autotile_rules[base_tile] = stored;
}

int Tileset::ResolveAutotile(int base_tile, std::uint8_t cardinal_mask) const {
  auto rule_it = autotile_rules.find(base_tile);
  if (rule_it == autotile_rules.end()) {
    return base_tile;
  }
  const AutotileRule& rule = rule_it->second;
  auto mask_it = rule.mask_to_tile.find(cardinal_mask & AutotileMask::kAll);
  if (mask_it != rule.mask_to_tile.end()) {
    return mask_it->second;
  }
  if (rule.default_tile >= 0) {
    return rule.default_tile;
  }
  return base_tile;
}

}  // namespace engine::renderer::tilemap
