// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_SOCKET_RIG_H_
#define ENGINE_RENDERER_SOCKET_RIG_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/socket_rig.h"

namespace engine::renderer {

using FrameSocketPose
    [[deprecated("Use engine::renderer::sprites::FrameSocketPose (removed in 0.3.0)")]] =
        engine::renderer::sprites::FrameSocketPose;
using ClipEventMarker
    [[deprecated("Use engine::renderer::sprites::ClipEventMarker (removed in 0.3.0)")]] =
        engine::renderer::sprites::ClipEventMarker;
using ClipMeta [[deprecated("Use engine::renderer::sprites::ClipMeta (removed in 0.3.0)")]] =
    engine::renderer::sprites::ClipMeta;
using SocketRig [[deprecated("Use engine::renderer::sprites::SocketRig (removed in 0.3.0)")]] =
    engine::renderer::sprites::SocketRig;
using RigRegistry [[deprecated("Use engine::renderer::sprites::RigRegistry (removed in 0.3.0)")]] =
    engine::renderer::sprites::RigRegistry;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SOCKET_RIG_H_
