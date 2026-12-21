// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_SPRITE_ANIMATION_H_
#define ENGINE_RENDERER_SPRITE_ANIMATION_H_

#include "engine/renderer/sprites/sprite_animation.h"

namespace engine::renderer {

using SpriteFrame [[deprecated("Use engine::renderer::sprites::SpriteFrame (removed in 0.3.0)")]] =
    engine::renderer::sprites::SpriteFrame;
using SpriteAnimation
    [[deprecated("Use engine::renderer::sprites::SpriteAnimation (removed in 0.3.0)")]] =
        engine::renderer::sprites::SpriteAnimation;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SPRITE_ANIMATION_H_
