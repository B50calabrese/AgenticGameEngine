#ifndef ENGINE_ECS_PHYSICS_COMPONENTS_H_
#define ENGINE_ECS_PHYSICS_COMPONENTS_H_

#include "engine/math/vector2.h"

#include <cstdint>

namespace engine::ecs {

struct RigidBody2DComponent {
  engine::math::Vector2 velocity{0.0f, 0.0f};
  float gravity_scale = 0.0f;
  float drag = 0.0f;
  bool is_kinematic = false;
};

struct BoxCollider2DComponent {
  engine::math::Vector2 size{32.0f, 32.0f};
  engine::math::Vector2 offset{0.0f, 0.0f};
  bool is_trigger = false;
  std::uint32_t layer = 0x00000001u;
  std::uint32_t mask = 0xFFFFFFFFu;
  bool is_one_way = false;
};

struct CircleCollider2DComponent {
  float radius = 16.0f;
  engine::math::Vector2 offset{0.0f, 0.0f};
  bool is_trigger = false;
  std::uint32_t layer = 0x00000001u;
  std::uint32_t mask = 0xFFFFFFFFu;
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_PHYSICS_COMPONENTS_H_
