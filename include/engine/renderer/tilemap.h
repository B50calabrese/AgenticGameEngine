// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TILEMAP_H_
#define ENGINE_RENDERER_TILEMAP_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/tilemap/tilemap.h"

namespace engine::renderer {

using TileColliderRect
    [[deprecated("Use engine::renderer::tilemap::TileColliderRect (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TileColliderRect;
using TileLayer [[deprecated("Use engine::renderer::tilemap::TileLayer (removed in 0.3.0)")]] =
    engine::renderer::tilemap::TileLayer;
using Tilemap [[deprecated("Use engine::renderer::tilemap::Tilemap (removed in 0.3.0)")]] =
    engine::renderer::tilemap::Tilemap;
using TileRange2D [[deprecated("Use engine::renderer::tilemap::TileRange2D (removed in 0.3.0)")]] =
    engine::renderer::tilemap::TileRange2D;
using TilemapSystem
    [[deprecated("Use engine::renderer::tilemap::TilemapSystem (removed in 0.3.0)")]] =
        engine::renderer::tilemap::TilemapSystem;
using TilemapComponent
    [[deprecated("Use engine::renderer::tilemap::Tilemap or engine::ecs::TilemapComponent (removed "
                 "in 0.3.0)")]] = engine::renderer::tilemap::Tilemap;
using engine::renderer::tilemap::ApplyAutotiling;
using engine::renderer::tilemap::BakeTilemapColliders;
using engine::renderer::tilemap::BuildAStarGridFromTilemap;
using engine::renderer::tilemap::ComputeCardinalMask;
using engine::renderer::tilemap::ComputeVisibleTileRange;
using engine::renderer::tilemap::RenderTilemap;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TILEMAP_H_
