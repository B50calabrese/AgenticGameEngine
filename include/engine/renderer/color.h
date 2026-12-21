// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_COLOR_H_
#define ENGINE_RENDERER_COLOR_H_

#include "engine/renderer/draw2d/color.h"

namespace engine::renderer {

using Color [[deprecated("Use engine::renderer::draw2d::Color (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Color;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_COLOR_H_
