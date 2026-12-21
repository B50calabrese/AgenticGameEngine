// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_RENDER_COMMAND_H_
#define ENGINE_RENDERER_RENDER_COMMAND_H_

#include "engine/renderer/hal/render_command.h"

namespace engine::renderer {

using BlendMode [[deprecated("Use engine::renderer::hal::BlendMode (removed in 0.3.0)")]] =
    engine::renderer::hal::BlendMode;
using RenderCommand [[deprecated("Use engine::renderer::hal::RenderCommand (removed in 0.3.0)")]] =
    engine::renderer::hal::RenderCommand;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_RENDER_COMMAND_H_
