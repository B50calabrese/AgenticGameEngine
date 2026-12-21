#include "engine/renderer/tilemap/tileset_loader.h"

#include "engine/assets/asset_manager.h"
#include "engine/renderer/tileset_loader_internal.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace engine::renderer::tilemap {

namespace {

using internal::ParseAutotileRules;
using internal::ParseColliderTable;
using internal::ParseSolidTiles;
using internal::ParseTileColors;
using internal::ParseTileMetadataTable;
using internal::ReadOptionalBoolField;
using internal::ReadOptionalIntField;
using internal::ReadOptionalPositiveFloatField;
using internal::ReadOptionalStringField;
using internal::SetError;
using internal::TryReadFloat;
using internal::TryReadInt;
using internal::TryReadUint32;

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
    parsed.texture_path = engine::assets::AssetManager::ResolvePath(parsed.texture_path);
    if (options.load_texture) {
      parsed.texture = engine::assets::AssetManager::GetTexture(parsed.texture_path);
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

  const std::string resolved_path = engine::assets::AssetManager::ResolvePath(path);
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

}  // namespace engine::renderer::tilemap
