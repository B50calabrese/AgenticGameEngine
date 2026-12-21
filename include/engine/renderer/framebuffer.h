// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_FRAMEBUFFER_H_
#define ENGINE_RENDERER_FRAMEBUFFER_H_

#include "engine/renderer/hal/framebuffer.h"

namespace engine::renderer {

using FramebufferSpecification
    [[deprecated("Use engine::renderer::hal::FramebufferSpecification (removed in 0.3.0)")]] =
        engine::renderer::hal::FramebufferSpecification;
using Framebuffer [[deprecated("Use engine::renderer::hal::Framebuffer (removed in 0.3.0)")]] =
    engine::renderer::hal::Framebuffer;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_FRAMEBUFFER_H_
