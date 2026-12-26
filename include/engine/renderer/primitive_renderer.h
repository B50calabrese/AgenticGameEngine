// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_PRIMITIVE_RENDERER_H_
#define ENGINE_RENDERER_PRIMITIVE_RENDERER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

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
