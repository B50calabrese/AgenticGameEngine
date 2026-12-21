// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_SHADER_H_
#define ENGINE_RENDERER_SHADER_H_

#include "engine/renderer/hal/shader.h"

namespace engine::renderer {

using Shader [[deprecated("Use engine::renderer::hal::Shader (removed in 0.3.0)")]] =
    engine::renderer::hal::Shader;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SHADER_H_
