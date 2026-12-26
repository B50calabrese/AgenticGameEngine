// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_BUFFER_H_
#define ENGINE_RENDERER_BUFFER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/hal/buffer.h"

namespace engine::renderer {

using ShaderDataType
    [[deprecated("Use engine::renderer::hal::ShaderDataType (removed in 0.3.0)")]] =
        engine::renderer::hal::ShaderDataType;
using BufferElement [[deprecated("Use engine::renderer::hal::BufferElement (removed in 0.3.0)")]] =
    engine::renderer::hal::BufferElement;
using BufferLayout [[deprecated("Use engine::renderer::hal::BufferLayout (removed in 0.3.0)")]] =
    engine::renderer::hal::BufferLayout;
using VertexBuffer [[deprecated("Use engine::renderer::hal::VertexBuffer (removed in 0.3.0)")]] =
    engine::renderer::hal::VertexBuffer;
using IndexBuffer [[deprecated("Use engine::renderer::hal::IndexBuffer (removed in 0.3.0)")]] =
    engine::renderer::hal::IndexBuffer;
using engine::renderer::hal::ShaderDataTypeSize;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_BUFFER_H_
