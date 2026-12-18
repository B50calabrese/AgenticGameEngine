#include "engine/renderer/tileset_loader.h"

#include "engine/core/asset_manager.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

namespace engine::renderer {

namespace {

struct LuaVmGuard {
  lua_State* state = nullptr;

  LuaVmGuard() {
    state = luaL_newstate();
    if (state != nullptr) {
      // Open only pure data/math/table/string standard libraries for safe tileset evaluation.
      luaL_requiref(state, "_G", luaopen_base, 1);
      lua_pop(state, 1);
      luaL_requiref(state, LUA_TABLIBNAME, luaopen_table, 1);
      lua_pop(state, 1);
      luaL_requiref(state, LUA_STRLIBNAME, luaopen_string, 1);
      lua_pop(state, 1);
      luaL_requiref(state, LUA_MATHLIBNAME, luaopen_math, 1);
      lua_pop(state, 1);

      lua_pushnil(state);
      lua_setglobal(state, "dofile");
      lua_pushnil(state);
      lua_setglobal(state, "loadfile");
    }
  }

  ~LuaVmGuard() {
    if (state != nullptr) {
      lua_close(state);
      state = nullptr;
    }
  }

  LuaVmGuard(const LuaVmGuard&) = delete;
  LuaVmGuard& operator=(const LuaVmGuard&) = delete;
};

void SetError(std::string* out_error, const std::string& msg) {
  if (out_error != nullptr) {
    *out_error = msg;
  }
}

bool TryReadInt(lua_State* L, int idx, int* out_val) {
  if (lua_isinteger(L, idx) != 0) {
    const lua_Integer v = lua_tointeger(L, idx);
    if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) {
      return false;
    }
    *out_val = static_cast<int>(v);
    return true;
  }
  if (lua_type(L, idx) == LUA_TNUMBER) {
    const lua_Number d = lua_tonumber(L, idx);
    const lua_Number fl = std::floor(d);
    if (d != fl || d < static_cast<lua_Number>(std::numeric_limits<int>::min()) ||
        d > static_cast<lua_Number>(std::numeric_limits<int>::max())) {
      return false;
    }
    *out_val = static_cast<int>(d);
    return true;
  }
  return false;
}

bool TryReadUint32(lua_State* L, int idx, std::uint32_t* out_val) {
  if (lua_isinteger(L, idx) != 0) {
    const lua_Integer v = lua_tointeger(L, idx);
    if (v < 0) {
      return false;
    }
    *out_val = static_cast<std::uint32_t>(v);
    return true;
  }
  if (lua_type(L, idx) == LUA_TNUMBER) {
    const lua_Number d = lua_tonumber(L, idx);
    if (d < 0.0 || d != std::floor(d) || d > 4294967295.0) {
      return false;
    }
    *out_val = static_cast<std::uint32_t>(d);
    return true;
  }
  return false;
}

bool TryReadFloat(lua_State* L, int idx, float* out_val) {
  if (lua_type(L, idx) != LUA_TNUMBER) {
    return false;
  }
  const lua_Number d = lua_tonumber(L, idx);
  if (!std::isfinite(d)) {
    return false;
  }
  *out_val = static_cast<float>(d);
  return true;
}

bool ReadOptionalStringField(lua_State* L, int table_idx, const char* key, std::string* out_val,
                             std::string* out_error) {
  lua_getfield(L, table_idx, key);
  const int t = lua_type(L, -1);
  if (t == LUA_TNIL) {
    lua_pop(L, 1);
    return true;
  }
  if (t != LUA_TSTRING) {
    lua_pop(L, 1);
    SetError(out_error, std::string("Field '") + key + "' must be a string.");
    return false;
  }
  *out_val = lua_tostring(L, -1);
  lua_pop(L, 1);
  return true;
}

bool ReadOptionalIntField(lua_State* L, int table_idx, const char* key, int min_val, int* out_val,
                          std::string* out_error) {
  lua_getfield(L, table_idx, key);
  const int t = lua_type(L, -1);
  if (t == LUA_TNIL) {
    lua_pop(L, 1);
    return true;
  }
  int parsed = 0;
  const bool ok = TryReadInt(L, -1, &parsed);
  lua_pop(L, 1);
  if (!ok || parsed < min_val) {
    SetError(out_error, std::string("Field '") + key +
                            "' must be an integer >= " + std::to_string(min_val) + ".");
    return false;
  }
  *out_val = parsed;
  return true;
}

bool ReadOptionalPositiveFloatField(lua_State* L, int table_idx, const char* key, bool* out_present,
                                    float* out_val, std::string* out_error) {
  lua_getfield(L, table_idx, key);
  const int t = lua_type(L, -1);
  if (t == LUA_TNIL) {
    lua_pop(L, 1);
    *out_present = false;
    return true;
  }
  float parsed = 0.0f;
  const bool ok = TryReadFloat(L, -1, &parsed);
  lua_pop(L, 1);
  if (!ok || parsed <= 0.0f) {
    SetError(out_error, std::string("Field '") + key + "' must be a positive number.");
    return false;
  }
  *out_present = true;
  *out_val = parsed;
  return true;
}

bool ReadOptionalBoolField(lua_State* L, int table_idx, const char* key, bool* out_val,
                           std::string* out_error) {
  lua_getfield(L, table_idx, key);
  const int t = lua_type(L, -1);
  if (t == LUA_TNIL) {
    lua_pop(L, 1);
    return true;
  }
  if (t != LUA_TBOOLEAN) {
    lua_pop(L, 1);
    SetError(out_error, std::string("Field '") + key + "' must be a boolean.");
    return false;
  }
  *out_val = (lua_toboolean(L, -1) != 0);
  lua_pop(L, 1);
  return true;
}

bool ParseColorTable(lua_State* L, int idx, Color* out_color, std::string* out_error) {
  if (!lua_istable(L, idx)) {
    SetError(out_error, "Color entry must be a table {r, g, b [, a]}.");
    return false;
  }

  float channels[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  const char* named_keys[4] = {"r", "g", "b", "a"};

  for (int i = 0; i < 4; ++i) {
    lua_rawgeti(L, idx, i + 1);
    if (lua_isnil(L, -1)) {
      lua_pop(L, 1);
      lua_getfield(L, idx, named_keys[i]);
    }
    if (lua_isnil(L, -1)) {
      lua_pop(L, 1);
      if (i < 3) {
        SetError(out_error, "Color table must specify r, g, b numeric channels.");
        return false;
      }
      continue;
    }
    if (!TryReadFloat(L, -1, &channels[i])) {
      lua_pop(L, 1);
      SetError(out_error, "Color channel values must be finite numbers.");
      return false;
    }
    lua_pop(L, 1);
  }

  *out_color = Color(channels[0], channels[1], channels[2], channels[3]);
  return true;
}

bool ParseCollisionShape(const std::string& shape_name, TileCollisionShape* out_shape,
                         std::string* out_error) {
  if (shape_name == "none") {
    *out_shape = TileCollisionShape::kNone;
    return true;
  }
  if (shape_name == "full" || shape_name == "full_box") {
    *out_shape = TileCollisionShape::kFullBox;
    return true;
  }
  if (shape_name == "one_way_top") {
    *out_shape = TileCollisionShape::kOneWayTop;
    return true;
  }
  if (shape_name == "custom" || shape_name == "custom_box") {
    *out_shape = TileCollisionShape::kCustomBox;
    return true;
  }
  SetError(out_error, "Unknown tile collision shape '" + shape_name + "'.");
  return false;
}

bool ParseTileFlagName(const std::string& flag_name, std::uint32_t* out_bit,
                       std::string* out_error) {
  if (flag_name == "solid") {
    *out_bit = TileFlagBits::kSolid;
    return true;
  }
  if (flag_name == "one_way") {
    *out_bit = TileFlagBits::kOneWay;
    return true;
  }
  if (flag_name == "hazard") {
    *out_bit = TileFlagBits::kHazard;
    return true;
  }
  if (flag_name == "trigger") {
    *out_bit = TileFlagBits::kTrigger;
    return true;
  }
  if (flag_name == "climbable") {
    *out_bit = TileFlagBits::kClimbable;
    return true;
  }
  SetError(out_error, "Unknown tile flag name '" + flag_name + "'.");
  return false;
}

bool ParseSolidTiles(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error) {
  lua_getfield(L, root_idx, "solid_tiles");
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    return true;
  }
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SetError(out_error, "Field 'solid_tiles' must be an array table of tile IDs.");
    return false;
  }

  const int table_idx = lua_absindex(L, -1);
  lua_pushnil(L);
  while (lua_next(L, table_idx) != 0) {
    int tile_id = -1;
    if (!TryReadInt(L, -1, &tile_id) || tile_id < 0) {
      lua_pop(L, 3);
      SetError(out_error, "Entries in 'solid_tiles' must be non-negative integers.");
      return false;
    }
    TileMetadata& meta = out_tileset->metadata[tile_id];
    meta.solid = true;
    meta.flags |= TileFlagBits::kSolid;
    lua_pop(L, 1);
  }

  lua_pop(L, 1);
  return true;
}

bool ParseTileColors(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error) {
  lua_getfield(L, root_idx, "tile_colors");
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    return true;
  }
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SetError(out_error, "Field 'tile_colors' must be a table keyed by tile ID.");
    return false;
  }

  const int table_idx = lua_absindex(L, -1);
  lua_pushnil(L);
  while (lua_next(L, table_idx) != 0) {
    int tile_id = -1;
    if (!TryReadInt(L, -2, &tile_id) || tile_id < 0) {
      lua_pop(L, 3);
      SetError(out_error, "Keys in 'tile_colors' must be non-negative integer tile IDs.");
      return false;
    }
    Color parsed_color;
    if (!ParseColorTable(L, lua_absindex(L, -1), &parsed_color, out_error)) {
      lua_pop(L, 3);
      return false;
    }
    TileMetadata& meta = out_tileset->metadata[tile_id];
    meta.tint = parsed_color;
    meta.has_color = true;
    lua_pop(L, 1);
  }

  lua_pop(L, 1);
  return true;
}

bool ParseColliderTable(lua_State* L, int idx, TileMetadata* out_meta, std::string* out_error) {
  if (!lua_istable(L, idx)) {
    SetError(out_error, "Tile 'collider' field must be a table.");
    return false;
  }

  auto read_opt_num = [&](const char* key, const char* alt_key, float* dest) -> bool {
    lua_getfield(L, idx, key);
    if (lua_isnil(L, -1) && alt_key != nullptr) {
      lua_pop(L, 1);
      lua_getfield(L, idx, alt_key);
    }
    if (lua_isnil(L, -1)) {
      lua_pop(L, 1);
      return true;
    }
    float v = 0.0f;
    const bool ok = TryReadFloat(L, -1, &v);
    lua_pop(L, 1);
    if (!ok) {
      SetError(out_error, std::string("Collider field '") + key + "' must be a number.");
      return false;
    }
    *dest = v;
    return true;
  };

  return read_opt_num("x", nullptr, &out_meta->collider_offset.x) &&
         read_opt_num("y", nullptr, &out_meta->collider_offset.y) &&
         read_opt_num("width", "w", &out_meta->collider_size.x) &&
         read_opt_num("height", "h", &out_meta->collider_size.y);
}

bool ParseTileMetadataTable(lua_State* L, int root_idx, Tileset* out_tileset,
                            std::string* out_error) {
  lua_getfield(L, root_idx, "tiles");
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    return true;
  }
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SetError(out_error, "Field 'tiles' must be a table keyed by tile ID.");
    return false;
  }

  const int table_idx = lua_absindex(L, -1);
  lua_pushnil(L);
  while (lua_next(L, table_idx) != 0) {
    int tile_id = -1;
    if (!TryReadInt(L, -2, &tile_id) || tile_id < 0) {
      lua_pop(L, 3);
      SetError(out_error, "Keys in 'tiles' must be non-negative integer tile IDs.");
      return false;
    }
    if (!lua_istable(L, -1)) {
      lua_pop(L, 3);
      SetError(out_error, "Each entry in 'tiles' must be a metadata table.");
      return false;
    }

    const int entry_idx = lua_absindex(L, -1);
    TileMetadata meta = out_tileset->metadata[tile_id];

    if (!ReadOptionalStringField(L, entry_idx, "name", &meta.name, out_error) ||
        !ReadOptionalBoolField(L, entry_idx, "solid", &meta.solid, out_error)) {
      lua_pop(L, 3);
      return false;
    }
    if (meta.solid) {
      meta.flags |= TileFlagBits::kSolid;
    }

    lua_getfield(L, entry_idx, "flags");
    if (!lua_isnil(L, -1)) {
      if (lua_isinteger(L, -1) != 0 || lua_type(L, -1) == LUA_TNUMBER) {
        std::uint32_t parsed_flags = 0u;
        if (!TryReadUint32(L, -1, &parsed_flags)) {
          lua_pop(L, 4);
          SetError(out_error, "Tile 'flags' must be a non-negative bitmask or string table.");
          return false;
        }
        meta.flags |= parsed_flags;
      } else if (lua_istable(L, -1)) {
        const int flags_idx = lua_absindex(L, -1);
        lua_pushnil(L);
        while (lua_next(L, flags_idx) != 0) {
          if (lua_type(L, -1) != LUA_TSTRING) {
            lua_pop(L, 6);
            SetError(out_error, "Entries in tile 'flags' table must be flag name strings.");
            return false;
          }
          std::uint32_t bit = 0u;
          if (!ParseTileFlagName(lua_tostring(L, -1), &bit, out_error)) {
            lua_pop(L, 6);
            return false;
          }
          meta.flags |= bit;
          lua_pop(L, 1);
        }
      } else {
        lua_pop(L, 4);
        SetError(out_error, "Tile 'flags' must be a non-negative integer or string array table.");
        return false;
      }
      if ((meta.flags & TileFlagBits::kSolid) != 0u) {
        meta.solid = true;
      }
    }
    lua_pop(L, 1);

    lua_getfield(L, entry_idx, "layer");
    if (!lua_isnil(L, -1)) {
      if (!TryReadUint32(L, -1, &meta.collision_layer)) {
        lua_pop(L, 4);
        SetError(out_error, "Tile 'layer' must be a non-negative 32-bit integer.");
        return false;
      }
    }
    lua_pop(L, 1);

    lua_getfield(L, entry_idx, "mask");
    if (!lua_isnil(L, -1)) {
      if (!TryReadUint32(L, -1, &meta.collision_mask)) {
        lua_pop(L, 4);
        SetError(out_error, "Tile 'mask' must be a non-negative 32-bit integer.");
        return false;
      }
    }
    lua_pop(L, 1);

    std::string shape_str;
    if (!ReadOptionalStringField(L, entry_idx, "shape", &shape_str, out_error)) {
      lua_pop(L, 3);
      return false;
    }
    if (!shape_str.empty() && !ParseCollisionShape(shape_str, &meta.collision_shape, out_error)) {
      lua_pop(L, 3);
      return false;
    }

    lua_getfield(L, entry_idx, "color");
    if (!lua_isnil(L, -1)) {
      if (!ParseColorTable(L, lua_absindex(L, -1), &meta.tint, out_error)) {
        lua_pop(L, 4);
        return false;
      }
      meta.has_color = true;
    }
    lua_pop(L, 1);

    lua_getfield(L, entry_idx, "collider");
    if (!lua_isnil(L, -1)) {
      if (!ParseColliderTable(L, lua_absindex(L, -1), &meta, out_error)) {
        lua_pop(L, 4);
        return false;
      }
    }
    lua_pop(L, 1);

    out_tileset->metadata[tile_id] = std::move(meta);
    lua_pop(L, 1);
  }

  lua_pop(L, 1);
  return true;
}

bool ParseAutotileRules(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error) {
  lua_getfield(L, root_idx, "autotiles");
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    return true;
  }
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SetError(out_error, "Field 'autotiles' must be a table keyed by base tile ID.");
    return false;
  }

  const int rules_idx = lua_absindex(L, -1);
  lua_pushnil(L);
  while (lua_next(L, rules_idx) != 0) {
    int base_tile = -1;
    if (!TryReadInt(L, -2, &base_tile) || base_tile < 0) {
      lua_pop(L, 3);
      SetError(out_error, "Keys in 'autotiles' must be non-negative integer base tile IDs.");
      return false;
    }
    if (!lua_istable(L, -1)) {
      lua_pop(L, 3);
      SetError(out_error, "Each entry in 'autotiles' must be a table.");
      return false;
    }

    const int rule_idx = lua_absindex(L, -1);
    AutotileRule rule;
    rule.base_tile = base_tile;

    if (!ReadOptionalIntField(L, rule_idx, "default_tile", -1, &rule.default_tile, out_error)) {
      lua_pop(L, 3);
      return false;
    }

    lua_getfield(L, rule_idx, "masks");
    if (!lua_isnil(L, -1)) {
      if (!lua_istable(L, -1)) {
        lua_pop(L, 4);
        SetError(out_error, "Autotile 'masks' field must be a table.");
        return false;
      }
      const int masks_idx = lua_absindex(L, -1);
      lua_pushnil(L);
      while (lua_next(L, masks_idx) != 0) {
        int mask_val = -1;
        int variant_tile = -1;
        if (!TryReadInt(L, -2, &mask_val) || mask_val < 0 || mask_val > AutotileMask::kAll) {
          lua_pop(L, 6);
          SetError(out_error, "Autotile mask keys must be integers in [0, 15].");
          return false;
        }
        if (!TryReadInt(L, -1, &variant_tile) || variant_tile < 0) {
          lua_pop(L, 6);
          SetError(out_error, "Autotile mask target tile IDs must be integers >= 0.");
          return false;
        }
        rule.mask_to_tile[static_cast<std::uint8_t>(mask_val)] = variant_tile;
        lua_pop(L, 1);
      }
    }
    lua_pop(L, 1);  // pop masks (or nil)

    out_tileset->SetAutotileRule(base_tile, rule);
    lua_pop(L, 1);  // pop value from autotiles
  }

  lua_pop(L, 1);
  return true;
}

bool LoadFromBuffer(const std::string& lua_source, const std::string& chunk_name,
                    Tileset* out_tileset, std::string* out_error,
                    const TilesetLoadOptions& options) {
  if (out_tileset == nullptr) {
    SetError(out_error, "TilesetLoader requires a non-null destination Tileset*.");
    return false;
  }

  LuaVmGuard vm;
  if (vm.state == nullptr) {
    SetError(out_error, "Failed to initialize sandboxed Lua VM for TilesetLoader.");
    return false;
  }

  lua_State* L = vm.state;
  const int load_status =
      luaL_loadbuffer(L, lua_source.data(), lua_source.size(), chunk_name.c_str());
  if (load_status != LUA_OK) {
    const char* err = lua_tostring(L, -1);
    SetError(out_error, err != nullptr ? err : "Unknown Lua syntax error in tileset script.");
    lua_pop(L, 1);
    return false;
  }

  if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
    const char* err = lua_tostring(L, -1);
    SetError(out_error, err != nullptr ? err : "Unknown Lua runtime error in tileset script.");
    lua_pop(L, 1);
    return false;
  }

  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    lua_getglobal(L, "tileset");
    if (!lua_istable(L, -1)) {
      lua_pop(L, 1);
      SetError(out_error, "Tileset script must return a table or define global 'tileset' table.");
      return false;
    }
  } else if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SetError(out_error, "Tileset script must evaluate to a table.");
    return false;
  }

  const int root_idx = lua_absindex(L, -1);
  Tileset parsed;

  if (!ReadOptionalStringField(L, root_idx, "name", &parsed.name, out_error) ||
      !ReadOptionalStringField(L, root_idx, "texture", &parsed.texture_path, out_error)) {
    lua_pop(L, 1);
    return false;
  }

  bool has_tile_size = false;
  bool has_tile_w = false;
  bool has_tile_h = false;
  if (!ReadOptionalPositiveFloatField(L, root_idx, "tile_size", &has_tile_size, &parsed.tile_size,
                                      out_error) ||
      !ReadOptionalPositiveFloatField(L, root_idx, "tile_width", &has_tile_w, &parsed.tile_width,
                                      out_error) ||
      !ReadOptionalPositiveFloatField(L, root_idx, "tile_height", &has_tile_h, &parsed.tile_height,
                                      out_error)) {
    lua_pop(L, 1);
    return false;
  }
  if (!has_tile_w) {
    parsed.tile_width = parsed.tile_size;
  }
  if (!has_tile_h) {
    parsed.tile_height = parsed.tile_size;
  }
  if (!has_tile_size && has_tile_w) {
    parsed.tile_size = parsed.tile_width;
  }

  int tex_w = 0;
  int tex_h = 0;
  if (!ReadOptionalIntField(L, root_idx, "columns", 1, &parsed.columns, out_error) ||
      !ReadOptionalIntField(L, root_idx, "rows", 1, &parsed.rows, out_error) ||
      !ReadOptionalIntField(L, root_idx, "margin", 0, &parsed.margin, out_error) ||
      !ReadOptionalIntField(L, root_idx, "spacing", 0, &parsed.spacing, out_error) ||
      !ReadOptionalIntField(L, root_idx, "texture_width", 0, &tex_w, out_error) ||
      !ReadOptionalIntField(L, root_idx, "texture_height", 0, &tex_h, out_error) ||
      !ReadOptionalBoolField(L, root_idx, "half_texel_inset", &parsed.half_texel_inset,
                             out_error) ||
      !ReadOptionalBoolField(L, root_idx, "top_to_bottom_rows", &parsed.top_to_bottom_rows,
                             out_error)) {
    lua_pop(L, 1);
    return false;
  }
  parsed.texture_width = static_cast<std::uint32_t>(tex_w);
  parsed.texture_height = static_cast<std::uint32_t>(tex_h);

  if (!ParseSolidTiles(L, root_idx, &parsed, out_error) ||
      !ParseTileColors(L, root_idx, &parsed, out_error) ||
      !ParseTileMetadataTable(L, root_idx, &parsed, out_error) ||
      !ParseAutotileRules(L, root_idx, &parsed, out_error)) {
    lua_pop(L, 1);
    return false;
  }

  lua_pop(L, 1);

  if (!parsed.texture_path.empty()) {
    parsed.texture_path = engine::core::AssetManager::ResolvePath(parsed.texture_path);
    if (options.load_texture) {
      parsed.texture = engine::core::AssetManager::GetTexture(parsed.texture_path);
      if (parsed.texture != nullptr && parsed.texture->IsLoaded()) {
        if (parsed.texture_width == 0) {
          parsed.texture_width = parsed.texture->GetWidth();
        }
        if (parsed.texture_height == 0) {
          parsed.texture_height = parsed.texture->GetHeight();
        }
      } else if (options.require_texture) {
        SetError(out_error, "Failed to load required tileset texture: " + parsed.texture_path);
        return false;
      }
    }
  } else if (options.require_texture) {
    SetError(out_error, "Tileset defines no 'texture' path while require_texture=true.");
    return false;
  }

  *out_tileset = std::move(parsed);
  return true;
}

}  // namespace

bool TilesetLoader::LoadFromFile(const std::string& path, Tileset* out_tileset,
                                 std::string* out_error, const TilesetLoadOptions& options) {
  if (out_tileset == nullptr) {
    SetError(out_error, "TilesetLoader requires a non-null destination Tileset*.");
    return false;
  }
  if (path.empty()) {
    SetError(out_error, "Tileset file path must not be empty.");
    return false;
  }

  const std::string resolved_path = engine::core::AssetManager::ResolvePath(path);
  std::error_code ec;
  if (!std::filesystem::exists(resolved_path, ec) ||
      std::filesystem::is_directory(resolved_path, ec)) {
    SetError(out_error, "Tileset file not found: " + resolved_path);
    return false;
  }

  std::ifstream file(resolved_path);
  if (!file.is_open()) {
    SetError(out_error, "Failed to open tileset file: " + resolved_path);
    return false;
  }

  std::ostringstream buffer;
  buffer << file.rdbuf();
  return LoadFromBuffer(buffer.str(), resolved_path, out_tileset, out_error, options);
}

bool TilesetLoader::LoadFromString(const std::string& lua_source, Tileset* out_tileset,
                                   std::string* out_error, const TilesetLoadOptions& options) {
  return LoadFromBuffer(lua_source, "tileset_inline.lua", out_tileset, out_error, options);
}

}  // namespace engine::renderer
