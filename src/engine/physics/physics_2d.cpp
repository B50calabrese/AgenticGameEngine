#include "engine/physics/physics_2d.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/ecs/components.h"

namespace engine::physics {

namespace {

struct ColliderEntry {
  engine::ecs::EntityId id = engine::ecs::kNullEntity;
  engine::math::Vector2 offset{0.0f, 0.0f};
  engine::math::Vector2 size{0.0f, 0.0f};
  bool is_trigger = false;
  std::uint32_t layer = 1u;
  std::uint32_t mask = 0xFFFFFFFFu;
};

bool LayersInteract(const ColliderEntry& a, const ColliderEntry& b) {
  return (a.layer & b.mask) != 0u && (b.layer & a.mask) != 0u;
}

std::uint64_t MakePairKey(engine::ecs::EntityId a, engine::ecs::EntityId b) {
  const std::uint32_t lo = std::min(a, b);
  const std::uint32_t hi = std::max(a, b);
  return (static_cast<std::uint64_t>(lo) << 32) | static_cast<std::uint64_t>(hi);
}

std::pair<engine::ecs::EntityId, engine::ecs::EntityId> UnpackPairKey(
    std::uint64_t key) {
  return {static_cast<engine::ecs::EntityId>(key >> 32),
          static_cast<engine::ecs::EntityId>(key & 0xFFFFFFFFu)};
}

std::unordered_map<const engine::ecs::Registry*,
                   std::unordered_map<std::uint64_t, bool>>&
GetContactCache() {
  static std::unordered_map<const engine::ecs::Registry*,
                            std::unordered_map<std::uint64_t, bool>>
      cache;
  return cache;
}

}  // namespace

void ResetPhysicsContacts(const engine::ecs::Registry& registry) {
  GetContactCache().erase(&registry);
}

void StepPhysics2D(engine::ecs::Registry& registry, float dt) {
  if (dt < 0.0f) {
    return;
  }

  // 1. Integrate velocities & gravity
  registry
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::RigidBody2DComponent>()
      .Each([&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
                engine::ecs::RigidBody2DComponent& rb) {
        if (!rb.is_kinematic) {
          rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
          tf.position.x += rb.velocity.x * dt;
          tf.position.y += rb.velocity.y * dt;
        }
      });

  // 2. Collect all colliders (solid + trigger) storing offset/size so live
  // transforms can be queried during resolution.
  std::vector<ColliderEntry> all_colliders;
  registry
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid,
                const engine::ecs::Transform2DComponent&,
                const engine::ecs::BoxCollider2DComponent& bc) {
        all_colliders.push_back(
            {eid, bc.offset, bc.size, bc.is_trigger, bc.layer, bc.mask});
      });

  // 3. Detect overlapping pairs before solid push-out so solid enter/exit fires
  std::unordered_map<std::uint64_t, bool> current_pairs;
  for (std::size_t i = 0; i < all_colliders.size(); ++i) {
    const auto& a = all_colliders[i];
    const auto& tfa =
        registry.GetComponent<engine::ecs::Transform2DComponent>(a.id);
    const float ax = tfa.position.x + a.offset.x;
    const float ay = tfa.position.y + a.offset.y;

    for (std::size_t j = i + 1; j < all_colliders.size(); ++j) {
      const auto& b = all_colliders[j];
      if (!LayersInteract(a, b)) {
        continue;
      }
      const auto& tfb =
          registry.GetComponent<engine::ecs::Transform2DComponent>(b.id);
      const float bx = tfb.position.x + b.offset.x;
      const float by = tfb.position.y + b.offset.y;

      const bool overlaps = ax < bx + b.size.x && ax + a.size.x > bx &&
                            ay < by + b.size.y && ay + a.size.y > by;
      if (overlaps) {
        current_pairs[MakePairKey(a.id, b.id)] = (a.is_trigger || b.is_trigger);
      }
    }
  }

  // 4. Resolve dynamic RigidBody2D against non-trigger, layer-matching
  // colliders using live transforms.
  registry
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::RigidBody2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid,
                engine::ecs::Transform2DComponent& tf,
                engine::ecs::RigidBody2DComponent& rb,
                const engine::ecs::BoxCollider2DComponent& bc) {
        if (rb.is_kinematic || bc.is_trigger) {
          return;
        }
        const ColliderEntry self{eid,      bc.offset, bc.size,
                                 bc.is_trigger, bc.layer, bc.mask};
        for (const auto& other : all_colliders) {
          if (other.id == eid || other.is_trigger ||
              !LayersInteract(self, other)) {
            continue;
          }
          const auto& other_tf =
              registry.GetComponent<engine::ecs::Transform2DComponent>(
                  other.id);
          const float ox_pos = other_tf.position.x + other.offset.x;
          const float oy_pos = other_tf.position.y + other.offset.y;

          const float ax = tf.position.x + bc.offset.x;
          const float ay = tf.position.y + bc.offset.y;
          const float aw = bc.size.x;
          const float ah = bc.size.y;

          const float ox = std::min(ax + aw, ox_pos + other.size.x) -
                           std::max(ax, ox_pos);
          const float oy = std::min(ay + ah, oy_pos + other.size.y) -
                           std::max(ay, oy_pos);
          if (ox > 0.0f && oy > 0.0f) {
            if (ox < oy) {
              const float dir =
                  (ax + aw * 0.5f < ox_pos + other.size.x * 0.5f) ? -1.0f
                                                                  : 1.0f;
              tf.position.x += dir * ox;
              rb.velocity.x = 0.0f;
            } else {
              const float dir =
                  (ay + ah * 0.5f < oy_pos + other.size.y * 0.5f) ? -1.0f
                                                                  : 1.0f;
              tf.position.y += dir * oy;
              rb.velocity.y = 0.0f;
            }
          }
        }
      });

  // 5. Diff contact pairs and emit enter / exit entity events
  auto& prev_pairs = GetContactCache()[&registry];

  for (const auto& [key, is_trigger] : current_pairs) {
    if (prev_pairs.find(key) == prev_pairs.end()) {
      const auto [a, b] = UnpackPairKey(key);
      const std::string ev_name =
          is_trigger ? "trigger_enter" : "collision_enter";
      if (registry.IsAlive(a)) {
        registry.Events().EmitTo(a, ev_name, std::to_string(b));
      }
      if (registry.IsAlive(b)) {
        registry.Events().EmitTo(b, ev_name, std::to_string(a));
      }
    }
  }

  for (const auto& [key, is_trigger] : prev_pairs) {
    if (current_pairs.find(key) == current_pairs.end()) {
      const auto [a, b] = UnpackPairKey(key);
      const std::string ev_name =
          is_trigger ? "trigger_exit" : "collision_exit";
      if (registry.IsAlive(a)) {
        registry.Events().EmitTo(a, ev_name, std::to_string(b));
      }
      if (registry.IsAlive(b)) {
        registry.Events().EmitTo(b, ev_name, std::to_string(a));
      }
    }
  }

  prev_pairs = std::move(current_pairs);
}

RaycastHit2D Raycast2D(const engine::ecs::Registry& registry,
                       const engine::math::Vector2& origin,
                       const engine::math::Vector2& direction,
                       float max_distance, std::uint32_t mask,
                       engine::ecs::EntityId ignore) {
  RaycastHit2D best;
  const float len =
      std::sqrt(direction.x * direction.x + direction.y * direction.y);
  if (len < 1e-6f || max_distance <= 0.0f) {
    return best;
  }
  const float dx = direction.x / len;
  const float dy = direction.y / len;

  float closest_t = max_distance;
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid,
                const engine::ecs::Transform2DComponent& tf,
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

        // X slab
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

        // Y slab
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

  return best;
}

std::vector<engine::ecs::EntityId> OverlapCircle(
    const engine::ecs::Registry& registry, const engine::math::Vector2& center,
    float radius, std::uint32_t mask) {
  std::vector<engine::ecs::EntityId> result;
  if (radius < 0.0f) {
    return result;
  }
  const float r2 = radius * radius;
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid,
                const engine::ecs::Transform2DComponent& tf,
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
  return result;
}

std::vector<engine::ecs::EntityId> OverlapBox(
    const engine::ecs::Registry& registry, const engine::math::Vector2& min_pt,
    const engine::math::Vector2& max_pt, std::uint32_t mask) {
  std::vector<engine::ecs::EntityId> result;
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg
      .GetView<engine::ecs::Transform2DComponent,
               engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid,
                const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::BoxCollider2DComponent& bc) {
        if ((bc.layer & mask) == 0u) {
          return;
        }
        const float min_x = tf.position.x + bc.offset.x;
        const float min_y = tf.position.y + bc.offset.y;
        const float max_x = min_x + bc.size.x;
        const float max_y = min_y + bc.size.y;

        if (min_x < max_pt.x && max_x > min_pt.x && min_y < max_pt.y &&
            max_y > min_pt.y) {
          result.push_back(eid);
        }
      });
  return result;
}

}  // namespace engine::physics
