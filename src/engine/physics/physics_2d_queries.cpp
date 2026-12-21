#include "engine/ecs/components.h"
#include "engine/physics/physics_2d.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace engine::physics {

RaycastHit2D Raycast2D(const engine::ecs::Registry& registry, const engine::math::Vector2& origin,
                       const engine::math::Vector2& direction, float max_distance,
                       std::uint32_t mask, engine::ecs::EntityId ignore) {
  RaycastHit2D best;
  const float len = std::sqrt(direction.x * direction.x + direction.y * direction.y);
  if (len < 1e-6f || max_distance <= 0.0f) {
    return best;
  }
  const float dx = direction.x / len;
  const float dy = direction.y / len;

  float closest_t = max_distance;
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::BoxCollider2DComponent& bc) {
        if (eid == ignore || (bc.layer & mask) == 0u) {
          return;
        }
        const float min_x = tf.position.x + bc.offset.x;
        const float min_y = tf.position.y + bc.offset.y;
        const float max_x = min_x + bc.size.x;
        const float max_y = min_y + bc.size.y;

        float t_min = 0.0f;
        float t_max = closest_t;
        engine::math::Vector2 hit_normal{0.0f, 0.0f};

        if (std::fabs(dx) < 1e-8f) {
          if (origin.x < min_x || origin.x > max_x) {
            return;
          }
        } else {
          const float inv_d = 1.0f / dx;
          float t1 = (min_x - origin.x) * inv_d;
          float t2 = (max_x - origin.x) * inv_d;
          float nx = -1.0f;
          if (t1 > t2) {
            std::swap(t1, t2);
            nx = 1.0f;
          }
          if (t1 > t_min) {
            t_min = t1;
            hit_normal = {nx, 0.0f};
          }
          t_max = std::min(t_max, t2);
          if (t_min > t_max) {
            return;
          }
        }

        if (std::fabs(dy) < 1e-8f) {
          if (origin.y < min_y || origin.y > max_y) {
            return;
          }
        } else {
          const float inv_d = 1.0f / dy;
          float t1 = (min_y - origin.y) * inv_d;
          float t2 = (max_y - origin.y) * inv_d;
          float ny = -1.0f;
          if (t1 > t2) {
            std::swap(t1, t2);
            ny = 1.0f;
          }
          if (t1 > t_min) {
            t_min = t1;
            hit_normal = {0.0f, ny};
          }
          t_max = std::min(t_max, t2);
          if (t_min > t_max) {
            return;
          }
        }

        if (t_min >= 0.0f && t_min <= closest_t) {
          closest_t = t_min;
          best.hit = true;
          best.entity = eid;
          best.distance = t_min;
          best.point = {origin.x + dx * t_min, origin.y + dy * t_min};
          best.normal = hit_normal;
        }
      });

  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::CircleCollider2DComponent& cc) {
        if (eid == ignore || (cc.layer & mask) == 0u || cc.radius <= 0.0f) {
          return;
        }
        const float cx = tf.position.x + cc.offset.x;
        const float cy = tf.position.y + cc.offset.y;
        const float ox = origin.x - cx;
        const float oy = origin.y - cy;
        const float b = ox * dx + oy * dy;
        const float c = ox * ox + oy * oy - cc.radius * cc.radius;
        if (c > 0.0f && b > 0.0f) {
          return;
        }
        const float disc = b * b - c;
        if (disc < 0.0f) {
          return;
        }
        float t = -b - std::sqrt(disc);
        if (t < 0.0f) {
          t = 0.0f;
        }
        if (t <= closest_t) {
          closest_t = t;
          best.hit = true;
          best.entity = eid;
          best.distance = t;
          best.point = {origin.x + dx * t, origin.y + dy * t};
          const float nx = best.point.x - cx;
          const float ny = best.point.y - cy;
          const float nlen = std::sqrt(nx * nx + ny * ny);
          best.normal = (nlen > 1e-6f) ? engine::math::Vector2{nx / nlen, ny / nlen}
                                       : engine::math::Vector2{-dx, -dy};
        }
      });

  return best;
}

std::vector<engine::ecs::EntityId> OverlapCircle(const engine::ecs::Registry& registry,
                                                 const engine::math::Vector2& center, float radius,
                                                 std::uint32_t mask) {
  std::vector<engine::ecs::EntityId> result;
  if (radius < 0.0f) {
    return result;
  }
  const float r2 = radius * radius;
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::BoxCollider2DComponent& bc) {
        if ((bc.layer & mask) == 0u) {
          return;
        }
        const float min_x = tf.position.x + bc.offset.x;
        const float min_y = tf.position.y + bc.offset.y;
        const float max_x = min_x + bc.size.x;
        const float max_y = min_y + bc.size.y;

        const float cx = std::clamp(center.x, min_x, max_x);
        const float cy = std::clamp(center.y, min_y, max_y);
        const float dx = center.x - cx;
        const float dy = center.y - cy;
        if (dx * dx + dy * dy <= r2) {
          result.push_back(eid);
        }
      });

  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::CircleCollider2DComponent& cc) {
        if ((cc.layer & mask) == 0u || cc.radius < 0.0f) {
          return;
        }
        const float dx = (tf.position.x + cc.offset.x) - center.x;
        const float dy = (tf.position.y + cc.offset.y) - center.y;
        const float rsum = radius + cc.radius;
        if (dx * dx + dy * dy <= rsum * rsum) {
          result.push_back(eid);
        }
      });
  return result;
}

std::vector<engine::ecs::EntityId> OverlapBox(const engine::ecs::Registry& registry,
                                              const engine::math::Vector2& min_pt,
                                              const engine::math::Vector2& max_pt,
                                              std::uint32_t mask) {
  std::vector<engine::ecs::EntityId> result;
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::BoxCollider2DComponent& bc) {
        if ((bc.layer & mask) == 0u) {
          return;
        }
        const float min_x = tf.position.x + bc.offset.x;
        const float min_y = tf.position.y + bc.offset.y;
        const float max_x = min_x + bc.size.x;
        const float max_y = min_y + bc.size.y;

        if (min_x < max_pt.x && max_x > min_pt.x && min_y < max_pt.y && max_y > min_pt.y) {
          result.push_back(eid);
        }
      });

  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::CircleCollider2DComponent& cc) {
        if ((cc.layer & mask) == 0u || cc.radius < 0.0f) {
          return;
        }
        const float cx = tf.position.x + cc.offset.x;
        const float cy = tf.position.y + cc.offset.y;
        const float qx = std::clamp(cx, min_pt.x, max_pt.x);
        const float qy = std::clamp(cy, min_pt.y, max_pt.y);
        const float dx = cx - qx;
        const float dy = cy - qy;
        if (dx * dx + dy * dy <= cc.radius * cc.radius) {
          result.push_back(eid);
        }
      });
  return result;
}

}  // namespace engine::physics
