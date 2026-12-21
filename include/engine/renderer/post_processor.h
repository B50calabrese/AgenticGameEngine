// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_POST_PROCESSOR_H_
#define ENGINE_RENDERER_POST_PROCESSOR_H_

#include "engine/renderer/effects/post_processor.h"

namespace engine::renderer {

using PostProcessEffect
    [[deprecated("Use engine::renderer::effects::PostProcessEffect (removed in 0.3.0)")]] =
        engine::renderer::effects::PostProcessEffect;
using PostProcessPass
    [[deprecated("Use engine::renderer::effects::PostProcessPass (removed in 0.3.0)")]] =
        engine::renderer::effects::PostProcessPass;
using PostProcessor
    [[deprecated("Use engine::renderer::effects::PostProcessor (removed in 0.3.0)")]] =
        engine::renderer::effects::PostProcessor;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_POST_PROCESSOR_H_
