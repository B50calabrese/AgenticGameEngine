// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TILESET_H_
#define ENGINE_RENDERER_TILESET_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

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
