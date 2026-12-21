#ifndef ENGINE_PHYSICS_PHYSICS_2D_INTERNAL_H_
#define ENGINE_PHYSICS_PHYSICS_2D_INTERNAL_H_

#include "engine/ecs/components.h"
#include "engine/ecs/entity.h"
#include "engine/math/vector2.h"

#include <cstdint>

namespace engine::physics::internal {

enum class ColliderShape {
  kBox = 0,
  kCircle,
};

struct ColliderEntry {
  engine::ecs::EntityId id = engine::ecs::kNullEntity;
  ColliderShape shape = ColliderShape::kBox;
  engine::math::Vector2 offset{0.0f, 0.0f};
  engine::math::Vector2 size{0.0f, 0.0f};
  float radius = 0.0f;
  bool is_trigger = false;
  bool is_one_way = false;
  float prev_bottom = 0.0f;
  std::uint32_t layer = 1u;
  std::uint32_t mask = 0xFFFFFFFFu;
};

constexpr float kOneWayEpsilon = 2.0f;
constexpr float kSpatialExpandPad = 2.0f;
constexpr int kMaxCellsPerCollider = 256;

bool LayersInteract(const ColliderEntry& a, const ColliderEntry& b);
void GetBounds(const ColliderEntry& entry, const engine::math::Vector2& tf_pos, float* out_min_x,
               float* out_min_y, float* out_max_x, float* out_max_y);
bool ShouldResolveOneWay(float prev_bottom, float velocity_y, float rider_min_x, float rider_max_x,
                         float rider_min_y, float plat_min_x, float plat_max_x, float plat_top);
bool TestShapesOverlap(const ColliderEntry& a, const engine::math::Vector2& pos_a,
                       const ColliderEntry& b, const engine::math::Vector2& pos_b);
void PushOutCircleVsCircle(engine::ecs::Transform2DComponent& tf,
                           engine::ecs::RigidBody2DComponent& rb, const engine::math::Vector2& ca,
                           float ra, const engine::math::Vector2& cb, float rb_rad);
bool ComputeCircleVsBoxPushOut(const engine::math::Vector2& circle_center, float radius, float bx0,
                               float by0, float bx1, float by1, engine::math::Vector2* out_normal,
                               float* out_penetration);

}  // namespace engine::physics::internal

#endif  // ENGINE_PHYSICS_PHYSICS_2D_INTERNAL_H_
