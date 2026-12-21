// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_FONT_H_
#define ENGINE_RENDERER_FONT_H_

#include "engine/renderer/draw2d/font.h"

namespace engine::renderer {

using GlyphMetrics [[deprecated("Use engine::renderer::draw2d::GlyphMetrics (removed in 0.3.0)")]] =
    engine::renderer::draw2d::GlyphMetrics;
using Font [[deprecated("Use engine::renderer::draw2d::Font (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Font;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_FONT_H_
