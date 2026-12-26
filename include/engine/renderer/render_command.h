// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_RENDER_COMMAND_H_
#define ENGINE_RENDERER_RENDER_COMMAND_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/hal/render_command.h"

namespace engine::renderer {

using BlendMode [[deprecated("Use engine::renderer::hal::BlendMode (removed in 0.3.0)")]] =
    engine::renderer::hal::BlendMode;
using RenderCommand [[deprecated("Use engine::renderer::hal::RenderCommand (removed in 0.3.0)")]] =
    engine::renderer::hal::RenderCommand;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_RENDER_COMMAND_H_
