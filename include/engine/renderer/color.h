// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_COLOR_H_
#define ENGINE_RENDERER_COLOR_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/draw2d/color.h"

namespace engine::renderer {

using Color [[deprecated("Use engine::renderer::draw2d::Color (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Color;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_COLOR_H_
