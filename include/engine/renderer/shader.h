// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_SHADER_H_
#define ENGINE_RENDERER_SHADER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/hal/shader.h"

namespace engine::renderer {

using Shader [[deprecated("Use engine::renderer::hal::Shader (removed in 0.3.0)")]] =
    engine::renderer::hal::Shader;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SHADER_H_
