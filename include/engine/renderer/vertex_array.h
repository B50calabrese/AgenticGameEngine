// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_VERTEX_ARRAY_H_
#define ENGINE_RENDERER_VERTEX_ARRAY_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/hal/vertex_array.h"

namespace engine::renderer {

using VertexArray [[deprecated("Use engine::renderer::hal::VertexArray (removed in 0.3.0)")]] =
    engine::renderer::hal::VertexArray;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_VERTEX_ARRAY_H_
