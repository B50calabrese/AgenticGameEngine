// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_LIGHTING_2D_H_
#define ENGINE_RENDERER_LIGHTING_2D_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/ecs/lighting_2d_system.h"
#include "engine/renderer/effects/lighting_2d.h"

namespace engine::renderer {

using PointLight2D
    [[deprecated("Use engine::renderer::effects::PointLight2D (removed in 0.3.0)")]] =
        engine::renderer::effects::PointLight2D;
using LightRenderer2D
    [[deprecated("Use engine::renderer::effects::LightRenderer2D (removed in 0.3.0)")]] =
        engine::renderer::effects::LightRenderer2D;
using PointLight2DComponent
    [[deprecated("Use engine::ecs::PointLight2DComponent (removed in 0.3.0)")]] =
        engine::ecs::PointLight2DComponent;

using engine::ecs::CollectLights;
using engine::renderer::effects::EvaluateLightAttenuation;
using engine::renderer::effects::EvaluateLightingAtPoint;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_LIGHTING_2D_H_
