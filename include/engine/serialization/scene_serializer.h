#ifndef ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
#define ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"

#include <string>

namespace engine::serialization {

/**
 * @brief Serializes and deserializes ECS Registry scenes to/from `.scene`
 * files.
 */
class SceneSerializer {
 public:
  static bool Save(const std::string& path, engine::ecs::Registry& registry);
  static bool Load(const std::string& path, engine::ecs::Registry& registry,
                   engine::ecs::EntityId* out_first_entity = nullptr);
};

}  // namespace engine::serialization

#endif  // ENGINE_SERIALIZATION_SCENE_SERIALIZER_H_
