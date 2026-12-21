// @deprecated-forwarding-header
#ifndef ENGINE_CORE_ASSET_MANAGER_H_
#define ENGINE_CORE_ASSET_MANAGER_H_

#include "engine/assets/asset_manager.h"

namespace engine::core {

using AssetManager [[deprecated("Use engine::assets::AssetManager (removed in 0.3.0)")]] =
    engine::assets::AssetManager;

}  // namespace engine::core

#endif  // ENGINE_CORE_ASSET_MANAGER_H_
