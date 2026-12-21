#include "engine/physics/physics_2d_internal.h"

#include <algorithm>
#include <cmath>

namespace engine::physics::internal {

bool LayersInteract(const ColliderEntry& a, const ColliderEntry& b) {
  return (a.layer & b.mask) != 0u && (b.layer & a.mask) != 0u;
}

void GetBounds(const ColliderEntry& entry, const engine::math::Vector2& tf_pos, float* out_min_x,
               float* out_min_y, float* out_max_x, float* out_max_y) {
  if (entry.shape == ColliderShape::kBox) {
    *out_min_x = tf_pos.x + entry.offset.x;
    *out_min_y = tf_pos.y + entry.offset.y;
    *out_max_x = *out_min_x + entry.size.x;
    *out_max_y = *out_min_y + entry.size.y;
  } else {
    const float cx = tf_pos.x + entry.offset.x;
    const float cy = tf_pos.y + entry.offset.y;
    const float r = std::max(0.0f, entry.radius);
    *out_min_x = cx - r;
    *out_min_y = cy - r;
    *out_max_x = cx + r;
    *out_max_y = cy + r;
  }
}

bool ShouldResolveOneWay(float prev_bottom, float velocity_y, float rider_min_x, float rider_max_x,
                         float rider_min_y, float plat_min_x, float plat_max_x, float plat_top) {
  if (velocity_y > 0.0f) {
    return false;
  }
  if (rider_max_x <= plat_min_x || rider_min_x >= plat_max_x) {
    return false;
  }
  return prev_bottom >= (plat_top - kOneWayEpsilon) && rider_min_y <= plat_top;
}

bool TestShapesOverlap(const ColliderEntry& a, const engine::math::Vector2& pos_a,
                       const ColliderEntry& b, const engine::math::Vector2& pos_b) {
  if (a.shape == ColliderShape::kBox && b.shape == ColliderShape::kBox) {
    const float ax0 = pos_a.x + a.offset.x;
    const float ay0 = pos_a.y + a.offset.y;
    const float bx0 = pos_b.x + b.offset.x;
    const float by0 = pos_b.y + b.offset.y;
    return ax0 < bx0 + b.size.x && ax0 + a.size.x > bx0 && ay0 < by0 + b.size.y &&
           ay0 + a.size.y > by0;
  }
  if (a.shape == ColliderShape::kCircle && b.shape == ColliderShape::kCircle) {
    if (a.radius < 0.0f || b.radius < 0.0f) {
      return false;
    }
    const float dx = (pos_b.x + b.offset.x) - (pos_a.x + a.offset.x);
    const float dy = (pos_b.y + b.offset.y) - (pos_a.y + a.offset.y);
    const float rsum = a.radius + b.radius;
    return (dx * dx + dy * dy) < (rsum * rsum);
  }

  const ColliderEntry& circle = (a.shape == ColliderShape::kCircle) ? a : b;
  const engine::math::Vector2& c_pos = (a.shape == ColliderShape::kCircle) ? pos_a : pos_b;
  const ColliderEntry& box = (a.shape == ColliderShape::kBox) ? a : b;
  const engine::math::Vector2& b_pos = (a.shape == ColliderShape::kBox) ? pos_a : pos_b;
  if (circle.radius < 0.0f || box.size.x <= 0.0f || box.size.y <= 0.0f) {
    return false;
  }
  const float cx = c_pos.x + circle.offset.x;
  const float cy = c_pos.y + circle.offset.y;
  const float bx0 = b_pos.x + box.offset.x;
  const float by0 = b_pos.y + box.offset.y;
  const float qx = std::clamp(cx, bx0, bx0 + box.size.x);
  const float qy = std::clamp(cy, by0, by0 + box.size.y);
  const float dx = cx - qx;
  const float dy = cy - qy;
  return (dx * dx + dy * dy) < (circle.radius * circle.radius);
}

void PushOutCircleVsCircle(engine::ecs::Transform2DComponent& tf,
                           engine::ecs::RigidBody2DComponent& rb, const engine::math::Vector2& ca,
                           float ra, const engine::math::Vector2& cb, float rb_rad) {
  if (ra < 0.0f || rb_rad < 0.0f) {
    return;
  }
  const float dx = ca.x - cb.x;
  const float dy = ca.y - cb.y;
  const float dist2 = dx * dx + dy * dy;
  const float rsum = ra + rb_rad;
  if (dist2 >= rsum * rsum) {
    return;
  }

  float nx = 0.0f;
  float ny = 1.0f;
  float pen = rsum;
  if (dist2 > 1e-8f) {
    const float dist = std::sqrt(dist2);
    nx = dx / dist;
    ny = dy / dist;
    pen = rsum - dist;
  }

  tf.position.x += nx * pen;
  tf.position.y += ny * pen;
  const float vn = rb.velocity.x * nx + rb.velocity.y * ny;
  if (vn < 0.0f) {
    rb.velocity.x -= nx * vn;
    rb.velocity.y -= ny * vn;
  }
}

bool ComputeCircleVsBoxPushOut(const engine::math::Vector2& circle_center, float radius, float bx0,
                               float by0, float bx1, float by1, engine::math::Vector2* out_normal,
                               float* out_penetration) {
  if (radius < 0.0f || bx1 <= bx0 || by1 <= by0) {
    return false;
  }
  const float qx = std::clamp(circle_center.x, bx0, bx1);
  const float qy = std::clamp(circle_center.y, by0, by1);
  const float dx = circle_center.x - qx;
  const float dy = circle_center.y - qy;
  const float dist2 = dx * dx + dy * dy;
  if (dist2 >= radius * radius) {
    return false;
  }

  if (dist2 > 1e-8f) {
    const float dist = std::sqrt(dist2);
    *out_normal = {dx / dist, dy / dist};
    *out_penetration = radius - dist;
    return true;
  }

  // Circle center is inside the box: push along minimum face distance.
  const float left_d = circle_center.x - bx0;
  const float right_d = bx1 - circle_center.x;
  const float bottom_d = circle_center.y - by0;
  const float top_d = by1 - circle_center.y;
  float best_d = left_d;
  engine::math::Vector2 n{-1.0f, 0.0f};
  if (right_d < best_d) {
    best_d = right_d;
    n = {1.0f, 0.0f};
  }
  if (bottom_d < best_d) {
    best_d = bottom_d;
    n = {0.0f, -1.0f};
  }
  if (top_d < best_d) {
    best_d = top_d;
    n = {0.0f, 1.0f};
  }
  *out_normal = n;
  *out_penetration = best_d + radius;
  return true;
}

}  // namespace engine::physics::internal
