// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_PRIMITIVE_RENDERER_H_
#define ENGINE_RENDERER_PRIMITIVE_RENDERER_H_

#include "engine/renderer/draw2d/primitive_renderer.h"

namespace engine::renderer {

using SpriteDrawParams
    [[deprecated("Use engine::renderer::draw2d::SpriteDrawParams (removed in 0.3.0)")]] =
        engine::renderer::draw2d::SpriteDrawParams;
using PrimitiveRenderer
    [[deprecated("Use engine::renderer::draw2d::PrimitiveRenderer (removed in 0.3.0)")]] =
        engine::renderer::draw2d::PrimitiveRenderer;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_PRIMITIVE_RENDERER_H_
