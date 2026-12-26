// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_FONT_H_
#define ENGINE_RENDERER_FONT_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/draw2d/font.h"

namespace engine::renderer {

using GlyphMetrics [[deprecated("Use engine::renderer::draw2d::GlyphMetrics (removed in 0.3.0)")]] =
    engine::renderer::draw2d::GlyphMetrics;
using Font [[deprecated("Use engine::renderer::draw2d::Font (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Font;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_FONT_H_
