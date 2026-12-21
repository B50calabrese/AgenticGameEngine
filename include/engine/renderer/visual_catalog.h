// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_VISUAL_CATALOG_H_
#define ENGINE_RENDERER_VISUAL_CATALOG_H_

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
