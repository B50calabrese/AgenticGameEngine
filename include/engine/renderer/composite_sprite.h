// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_COMPOSITE_SPRITE_H_
#define ENGINE_RENDERER_COMPOSITE_SPRITE_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/composite_sprite.h"

namespace engine::renderer {

using SlotBindingMode
    [[deprecated("Use engine::renderer::sprites::SlotBindingMode (removed in 0.3.0)")]] =
        engine::renderer::sprites::SlotBindingMode;
using LayerSlot [[deprecated("Use engine::renderer::sprites::LayerSlot (removed in 0.3.0)")]] =
    engine::renderer::sprites::LayerSlot;
using CompositeSprite
    [[deprecated("Use engine::renderer::sprites::CompositeSprite (removed in 0.3.0)")]] =
        engine::renderer::sprites::CompositeSprite;
using engine::renderer::sprites::kInvalidAtlasRegionId;
using engine::renderer::sprites::kInvalidLayerIndex;
using engine::renderer::sprites::kInvalidRigId;
using engine::renderer::sprites::kInvalidSocketId;
using engine::renderer::sprites::kInvalidVisualId;
using engine::renderer::sprites::kMaxCompositeLayers;
using engine::renderer::sprites::kMaxZBias;
using engine::renderer::sprites::kMinZBias;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_COMPOSITE_SPRITE_H_
