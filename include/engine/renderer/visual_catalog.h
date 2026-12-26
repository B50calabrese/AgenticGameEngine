// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_VISUAL_CATALOG_H_
#define ENGINE_RENDERER_VISUAL_CATALOG_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/renderer/sprites/visual_catalog.h"

namespace engine::renderer {

using AtlasRegion [[deprecated("Use engine::renderer::sprites::AtlasRegion (removed in 0.3.0)")]] =
    engine::renderer::sprites::AtlasRegion;
using VisualEntry [[deprecated("Use engine::renderer::sprites::VisualEntry (removed in 0.3.0)")]] =
    engine::renderer::sprites::VisualEntry;
using VisualCatalog
    [[deprecated("Use engine::renderer::sprites::VisualCatalog (removed in 0.3.0)")]] =
        engine::renderer::sprites::VisualCatalog;
using engine::renderer::sprites::EquipVisual;
using engine::renderer::sprites::EquipVisualByName;
using engine::renderer::sprites::SetAnimation;
using engine::renderer::sprites::SetAnimationByName;
using engine::renderer::sprites::UnequipLayer;
using engine::renderer::sprites::UnequipLayerByName;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_VISUAL_CATALOG_H_
