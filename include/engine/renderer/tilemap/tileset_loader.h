#ifndef ENGINE_RENDERER_TILEMAP_TILESET_LOADER_H_
#define ENGINE_RENDERER_TILEMAP_TILESET_LOADER_H_

#include "engine/renderer/tilemap/tileset.h"

#include <string>

namespace engine::renderer::tilemap {

/**
 * @brief Options controlling texture resolution when loading a Tileset from
 * a Lua data/config definition.
 */
struct TilesetLoadOptions {
  bool load_texture = true;
  bool require_texture = false;
};

/**
 * @brief Loads Tileset definitions from sandboxed `.lua` data/config scripts.
 *
 * Asset and texture paths are resolved through `AssetManager::ResolvePath` and
 * `AssetManager::GetTexture`. On failure, `out_tileset` is never partially
 * mutated.
 */
class TilesetLoader {
 public:
  static bool LoadFromFile(const std::string& path, Tileset* out_tileset,
                           std::string* out_error = nullptr,
                           const TilesetLoadOptions& options = {});

  static bool LoadFromString(const std::string& lua_source, Tileset* out_tileset,
                             std::string* out_error = nullptr,
                             const TilesetLoadOptions& options = {});
};

}  // namespace engine::renderer::tilemap

#endif  // ENGINE_RENDERER_TILEMAP_TILESET_LOADER_H_
