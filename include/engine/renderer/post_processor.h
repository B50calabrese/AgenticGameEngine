// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_POST_PROCESSOR_H_
#define ENGINE_RENDERER_POST_PROCESSOR_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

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
