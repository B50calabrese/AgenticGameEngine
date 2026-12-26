// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_SPRITE_ANIMATION_H_
#define ENGINE_RENDERER_SPRITE_ANIMATION_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/sprite_animation.h"

namespace engine::renderer {

using SpriteFrame [[deprecated("Use engine::renderer::sprites::SpriteFrame (removed in 0.3.0)")]] =
    engine::renderer::sprites::SpriteFrame;
using SpriteAnimation
    [[deprecated("Use engine::renderer::sprites::SpriteAnimation (removed in 0.3.0)")]] =
        engine::renderer::sprites::SpriteAnimation;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SPRITE_ANIMATION_H_
