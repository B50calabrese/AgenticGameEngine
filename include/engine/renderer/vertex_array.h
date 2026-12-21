// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_VERTEX_ARRAY_H_
#define ENGINE_RENDERER_VERTEX_ARRAY_H_

#include "engine/renderer/hal/vertex_array.h"

namespace engine::renderer {

using VertexArray [[deprecated("Use engine::renderer::hal::VertexArray (removed in 0.3.0)")]] =
    engine::renderer::hal::VertexArray;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_VERTEX_ARRAY_H_
