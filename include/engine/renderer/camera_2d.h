// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_CAMERA_2D_H_
#define ENGINE_RENDERER_CAMERA_2D_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/ecs/camera_2d_system.h"

namespace engine::renderer {

using Camera2DComponent [[deprecated("Use engine::ecs::Camera2DComponent (removed in 0.3.0)")]] =
    engine::ecs::Camera2DComponent;
using CameraBounds2D [[deprecated("Use engine::ecs::CameraBounds2D (removed in 0.3.0)")]] =
    engine::ecs::CameraBounds2D;
using Camera2DSystem [[deprecated("Use engine::ecs::Camera2DSystem (removed in 0.3.0)")]] =
    engine::ecs::Camera2DSystem;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_CAMERA_2D_H_
