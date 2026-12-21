// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TEXTURE_ATLAS_H_
#define ENGINE_RENDERER_TEXTURE_ATLAS_H_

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
