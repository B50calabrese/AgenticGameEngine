#ifndef ENGINE_RENDERER_TILESET_LOADER_INTERNAL_H_
#define ENGINE_RENDERER_TILESET_LOADER_INTERNAL_H_

#include "engine/renderer/tilemap/tileset_loader.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <string>

namespace engine::renderer::tilemap::internal {

void SetError(std::string* out_error, const std::string& msg);
bool ParseSolidTiles(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error);
bool ParseTileColors(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error);
bool ParseAutotileRules(lua_State* L, int root_idx, Tileset* out_tileset, std::string* out_error);
bool TryReadInt(lua_State* L, int idx, int* out_val);
bool TryReadUint32(lua_State* L, int idx, std::uint32_t* out_val);
bool TryReadFloat(lua_State* L, int idx, float* out_val);
bool ReadOptionalStringField(lua_State* L, int table_idx, const char* key, std::string* out_val,
                             std::string* out_error);
bool ReadOptionalIntField(lua_State* L, int table_idx, const char* key, int min_val, int* out_val,
                          std::string* out_error);
bool ReadOptionalPositiveFloatField(lua_State* L, int table_idx, const char* key, bool* out_present,
                                    float* out_val, std::string* out_error);
bool ReadOptionalBoolField(lua_State* L, int table_idx, const char* key, bool* out_val,
                           std::string* out_error);
bool ParseColliderTable(lua_State* L, int idx, TileMetadata* out_meta, std::string* out_error);
bool ParseTileMetadataTable(lua_State* L, int root_idx, Tileset* out_tileset,
                            std::string* out_error);

}  // namespace engine::renderer::tilemap::internal

#endif  // ENGINE_RENDERER_TILESET_LOADER_INTERNAL_H_
