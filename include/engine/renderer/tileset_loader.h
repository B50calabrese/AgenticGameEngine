// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TILESET_LOADER_H_
#define ENGINE_RENDERER_TILESET_LOADER_H_

#include "engine/renderer/tilemap/tileset_loader.h"

namespace engine::renderer {

using TilesetLoadOptions
    [[deprecated("Use engine::renderer::tilemap::TilesetLoadOptions (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TilesetLoadOptions;
using TilesetLoader
    [[deprecated("Use engine::renderer::tilemap::TilesetLoader (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TilesetLoader;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TILESET_LOADER_H_
