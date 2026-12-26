// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_MATERIAL_H_
#define ENGINE_RENDERER_MATERIAL_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/draw2d/material.h"

namespace engine::renderer {

using MaterialPreset
    [[deprecated("Use engine::renderer::draw2d::MaterialPreset (removed in 0.3.0)")]] =
        engine::renderer::draw2d::MaterialPreset;
using Material2D [[deprecated("Use engine::renderer::draw2d::Material2D (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Material2D;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_MATERIAL_H_
