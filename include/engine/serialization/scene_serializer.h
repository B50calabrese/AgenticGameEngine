// @deprecated-forwarding-header
#ifndef ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
#define ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_

#include "engine/ecs/scene_serializer.h"

namespace engine::serialization {

using SceneSerializer [[deprecated("Use engine::ecs::SceneSerializer (removed in 0.3.0)")]] =
    engine::ecs::SceneSerializer;

}  // namespace engine::serialization

#endif  // ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
