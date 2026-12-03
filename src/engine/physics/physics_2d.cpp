#include "engine/physics/physics_2d.h"

#include "engine/ecs/components.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace engine::physics {

void StepPhysics2D(engine::ecs::Registry& registry, float dt) {
  if (dt < 0.0f) {
    return;
  }

  // 1. Integrate velocities & gravity
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent>().Each(
      [&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
          engine::ecs::RigidBody2DComponent& rb) {
        if (!rb.is_kinematic) {
          rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
          tf.position.x += rb.velocity.x * dt;
          tf.position.y += rb.velocity.y * dt;
        }
      });

  // 2. Collect all non-trigger colliders
  struct ColliderEntry {
    engine::ecs::EntityId id;
    engine::math::Vector2 offset;
    engine::math::Vector2 size;
  };
  std::vector<ColliderEntry> colliders;
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent&,
          const engine::ecs::BoxCollider2DComponent& bc) {
        if (!bc.is_trigger) {
          colliders.push_back({eid, bc.offset, bc.size});
        }
      });

  // 3. Resolve dynamic RigidBody2D against static/other colliders using live transforms
  registry
      .GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, engine::ecs::Transform2DComponent& tf,
                engine::ecs::RigidBody2DComponent& rb,
                const engine::ecs::BoxCollider2DComponent& bc) {
        if (rb.is_kinematic || bc.is_trigger) {
          return;
        }
        for (const auto& other : colliders) {
          if (other.id == eid) {
            continue;
          }
          const auto& other_tf = registry.GetComponent<engine::ecs::Transform2DComponent>(other.id);
          const float ox_pos = other_tf.position.x + other.offset.x;
          const float oy_pos = other_tf.position.y + other.offset.y;

          const float ax = tf.position.x + bc.offset.x;
          const float ay = tf.position.y + bc.offset.y;
          const float aw = bc.size.x;
          const float ah = bc.size.y;

          const float ox = std::min(ax + aw, ox_pos + other.size.x) - std::max(ax, ox_pos);
          const float oy = std::min(ay + ah, oy_pos + other.size.y) - std::max(ay, oy_pos);
          if (ox > 0.0f && oy > 0.0f) {
            if (ox < oy) {
              const float dir = (ax + aw * 0.5f < ox_pos + other.size.x * 0.5f) ? -1.0f : 1.0f;
              tf.position.x += dir * ox;
              rb.velocity.x = 0.0f;
            } else {
              const float dir = (ay + ah * 0.5f < oy_pos + other.size.y * 0.5f) ? -1.0f : 1.0f;
              tf.position.y += dir * oy;
              rb.velocity.y = 0.0f;
            }
          }
        }
      });
}

}  // namespace engine::physics
