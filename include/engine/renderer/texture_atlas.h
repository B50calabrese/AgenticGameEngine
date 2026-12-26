// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TEXTURE_ATLAS_H_
#define ENGINE_RENDERER_TEXTURE_ATLAS_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/texture_atlas.h"

namespace engine::renderer {

using SpriteRegion
    [[deprecated("Use engine::renderer::sprites::SpriteRegion (removed in 0.3.0)")]] =
        engine::renderer::sprites::SpriteRegion;
using TextureAtlas
    [[deprecated("Use engine::renderer::sprites::TextureAtlas (removed in 0.3.0)")]] =
        engine::renderer::sprites::TextureAtlas;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TEXTURE_ATLAS_H_
