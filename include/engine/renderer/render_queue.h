// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_RENDER_QUEUE_H_
#define ENGINE_RENDERER_RENDER_QUEUE_H_

#include "engine/renderer/draw2d/render_queue.h"

namespace engine::renderer {

using RenderQueue [[deprecated("Use engine::renderer::draw2d::RenderQueue (removed in 0.3.0)")]] =
    engine::renderer::draw2d::RenderQueue;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_RENDER_QUEUE_H_
