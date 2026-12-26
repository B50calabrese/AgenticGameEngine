// @deprecated-forwarding-header
#ifndef ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
#define ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/ecs/scene_serializer.h"

namespace engine::serialization {

using SceneSerializer [[deprecated("Use engine::ecs::SceneSerializer (removed in 0.3.0)")]] =
    engine::ecs::SceneSerializer;

}  // namespace engine::serialization

#endif  // ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
