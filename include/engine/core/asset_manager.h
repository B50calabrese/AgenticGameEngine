// @deprecated-forwarding-header
#ifndef ENGINE_CORE_ASSET_MANAGER_H_
#define ENGINE_CORE_ASSET_MANAGER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/assets/asset_manager.h"

namespace engine::core {

using AssetManager [[deprecated("Use engine::assets::AssetManager (removed in 0.3.0)")]] =
    engine::assets::AssetManager;

}  // namespace engine::core

#endif  // ENGINE_CORE_ASSET_MANAGER_H_
