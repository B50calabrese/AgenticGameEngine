// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TILESET_H_
#define ENGINE_RENDERER_TILESET_H_

#include "engine/renderer/tilemap/tileset.h"

namespace engine::renderer {

using TileCollisionShape
    [[deprecated("Use engine::renderer::tilemap::TileCollisionShape (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TileCollisionShape;
using TileMetadata
    [[deprecated("Use engine::renderer::tilemap::TileMetadata (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TileMetadata;
using AutotileRule
    [[deprecated("Use engine::renderer::tilemap::AutotileRule (removed in 0.3.0)")]] =
        engine::renderer::tilemap::AutotileRule;
using Tileset [[deprecated("Use engine::renderer::tilemap::Tileset (removed in 0.3.0)")]] =
    engine::renderer::tilemap::Tileset;
namespace TileFlagBits = engine::renderer::tilemap::TileFlagBits;
namespace AutotileMask = engine::renderer::tilemap::AutotileMask;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TILESET_H_
