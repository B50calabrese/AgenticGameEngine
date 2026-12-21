// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_MATERIAL_H_
#define ENGINE_RENDERER_MATERIAL_H_

#include "engine/renderer/draw2d/material.h"

namespace engine::renderer {

using MaterialPreset
    [[deprecated("Use engine::renderer::draw2d::MaterialPreset (removed in 0.3.0)")]] =
        engine::renderer::draw2d::MaterialPreset;
using Material2D [[deprecated("Use engine::renderer::draw2d::Material2D (removed in 0.3.0)")]] =
    engine::renderer::draw2d::Material2D;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_MATERIAL_H_
