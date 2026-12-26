// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_FRAMEBUFFER_H_
#define ENGINE_RENDERER_FRAMEBUFFER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/hal/framebuffer.h"

namespace engine::renderer {

using FramebufferSpecification
    [[deprecated("Use engine::renderer::hal::FramebufferSpecification (removed in 0.3.0)")]] =
        engine::renderer::hal::FramebufferSpecification;
using Framebuffer [[deprecated("Use engine::renderer::hal::Framebuffer (removed in 0.3.0)")]] =
    engine::renderer::hal::Framebuffer;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_FRAMEBUFFER_H_
