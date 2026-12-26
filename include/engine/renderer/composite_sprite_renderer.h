// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_COMPOSITE_SPRITE_RENDERER_H_
#define ENGINE_RENDERER_COMPOSITE_SPRITE_RENDERER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/composite_sprite_renderer.h"

namespace engine::renderer {

using CompositeAnimEvent
    [[deprecated("Use engine::renderer::sprites::CompositeAnimEvent (removed in 0.3.0)")]] =
        engine::renderer::sprites::CompositeAnimEvent;
using CompositeQuad
    [[deprecated("Use engine::renderer::sprites::CompositeQuad (removed in 0.3.0)")]] =
        engine::renderer::sprites::CompositeQuad;
using SocketTransform
    [[deprecated("Use engine::renderer::sprites::SocketTransform (removed in 0.3.0)")]] =
        engine::renderer::sprites::SocketTransform;
using engine::renderer::sprites::AdvanceCompositeAnimation;
using engine::renderer::sprites::BuildCompositeDrawList;
using engine::renderer::sprites::PackCompositeSortKey;
using engine::renderer::sprites::QuerySocketTransform;
using engine::renderer::sprites::QuerySocketTransformByName;
using engine::renderer::sprites::SubmitCompositeQuads;
using engine::renderer::sprites::SubmitCompositeSprite;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_COMPOSITE_SPRITE_RENDERER_H_
