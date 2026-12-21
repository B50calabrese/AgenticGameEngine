#ifndef ENGINE_ECS_SCENE_SERIALIZER_H_
#define ENGINE_ECS_SCENE_SERIALIZER_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"

#include <string>

namespace engine::ecs {

/**
 * @brief Serializes and deserializes ECS Registry scenes to/from `.scene`
 * files.
 */
class SceneSerializer {
 public:
  static bool Save(const std::string& path, Registry& registry);
  static bool Load(const std::string& path, Registry& registry,
                   EntityId* out_first_entity = nullptr);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_SCENE_SERIALIZER_H_
