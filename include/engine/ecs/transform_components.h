#ifndef ENGINE_ECS_TRANSFORM_COMPONENTS_H_
#define ENGINE_ECS_TRANSFORM_COMPONENTS_H_

#include "engine/math/vector2.h"

namespace engine::ecs {

struct Transform2DComponent {
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 scale{1.0f, 1.0f};
  float rotation_radians = 0.0f;
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_TRANSFORM_COMPONENTS_H_
