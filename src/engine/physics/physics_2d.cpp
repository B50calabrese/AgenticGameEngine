#include "engine/physics/physics_2d.h"

#include "engine/ecs/components.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::physics {

namespace {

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

float& BroadphaseCellSize() {
  static float cell_size = 64.0f;
  return cell_size;
}

std::uint64_t PackCellKey(int cx, int cy) {
  const auto ux = static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx));
  const auto uy = static_cast<std::uint64_t>(static_cast<std::uint32_t>(cy));
  return (ux << 32) | uy;
}

std::uint64_t MakePairKey(engine::ecs::EntityId a, engine::ecs::EntityId b) {
  const std::uint32_t lo = std::min(a, b);
  const std::uint32_t hi = std::max(a, b);
  return (static_cast<std::uint64_t>(lo) << 32) | static_cast<std::uint64_t>(hi);
}

std::uint64_t MakeIndexPairKey(std::size_t a, std::size_t b) {
  const std::uint32_t lo = static_cast<std::uint32_t>(std::min(a, b));
  const std::uint32_t hi = static_cast<std::uint32_t>(std::max(a, b));
  return (static_cast<std::uint64_t>(lo) << 32) | static_cast<std::uint64_t>(hi);
}

std::pair<engine::ecs::EntityId, engine::ecs::EntityId> UnpackPairKey(std::uint64_t key) {
  return {static_cast<engine::ecs::EntityId>(key >> 32),
          static_cast<engine::ecs::EntityId>(key & 0xFFFFFFFFu)};
}

struct BroadphaseScratch {
  std::vector<ColliderEntry> colliders;
  std::unordered_map<engine::ecs::EntityId, float> prev_bottoms;
  std::unordered_map<std::uint64_t, std::vector<std::size_t>> grid;
  std::vector<std::uint64_t> active_cells;
  std::vector<std::size_t> oversized;
  std::unordered_set<std::uint64_t> seen_pairs;
  std::vector<std::pair<std::size_t, std::size_t>> candidate_pairs;
  std::vector<std::vector<std::size_t>> neighbors;
  std::unordered_map<std::uint64_t, bool> current_pairs;

  void ResetFrame() {
    colliders.clear();
    prev_bottoms.clear();
    for (const std::uint64_t key : active_cells) {
      grid[key].clear();
    }
    active_cells.clear();
    if (grid.size() > 4096) {
      grid.clear();
    }
    oversized.clear();
    seen_pairs.clear();
    candidate_pairs.clear();
    for (auto& nb : neighbors) {
      nb.clear();
    }
    current_pairs.clear();
  }
};

BroadphaseScratch& GetScratch() {
  static BroadphaseScratch scratch;
  return scratch;
}

std::unordered_map<const engine::ecs::Registry*, std::unordered_map<std::uint64_t, bool>>&
GetContactCache() {
  static std::unordered_map<const engine::ecs::Registry*, std::unordered_map<std::uint64_t, bool>>
      cache;
  return cache;
}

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

void RecordCandidatePair(std::size_t a_idx, std::size_t b_idx, BroadphaseScratch& s) {
  if (a_idx == b_idx) {
    return;
  }
  const std::uint64_t key = MakeIndexPairKey(a_idx, b_idx);
  if (!s.seen_pairs.insert(key).second) {
    return;
  }
  const std::size_t lo = std::min(a_idx, b_idx);
  const std::size_t hi = std::max(a_idx, b_idx);
  s.candidate_pairs.emplace_back(lo, hi);
  s.neighbors[lo].push_back(hi);
  s.neighbors[hi].push_back(lo);
}

}  // namespace

void ResetPhysicsContacts(const engine::ecs::Registry& registry) {
  GetContactCache().erase(&registry);
}

void SetPhysicsBroadphaseCellSize(float cell_size) {
  BroadphaseCellSize() = std::max(4.0f, cell_size);
}

float GetPhysicsBroadphaseCellSize() {
  return BroadphaseCellSize();
}

void StepPhysics2D(engine::ecs::Registry& registry, float dt) {
  if (dt < 0.0f) {
    return;
  }

  BroadphaseScratch& s = GetScratch();
  s.ResetFrame();

  // 1. Capture pre-integration bottoms & build collider table
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::BoxCollider2DComponent& bc) {
        const float bottom = tf.position.y + bc.offset.y;
        s.prev_bottoms[eid] = bottom;
        s.colliders.push_back({eid, ColliderShape::kBox, bc.offset, bc.size, 0.0f, bc.is_trigger,
                               bc.is_one_way, bottom, bc.layer, bc.mask});
      });

  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::CircleCollider2DComponent& cc) {
        const float bottom = tf.position.y + cc.offset.y - std::max(0.0f, cc.radius);
        s.prev_bottoms[eid] = bottom;
        const float diam = std::max(0.0f, cc.radius) * 2.0f;
        s.colliders.push_back({eid,
                               ColliderShape::kCircle,
                               cc.offset,
                               {diam, diam},
                               cc.radius,
                               cc.is_trigger,
                               false,
                               bottom,
                               cc.layer,
                               cc.mask});
      });

  // 2. Integrate velocities, gravity & linear damping (`drag`)
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent>().Each(
      [&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
          engine::ecs::RigidBody2DComponent& rb) {
        if (!rb.is_kinematic) {
          rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
          if (rb.drag > 0.0f && dt > 0.0f) {
            const float damping = std::exp(-rb.drag * dt);
            rb.velocity.x *= damping;
            rb.velocity.y *= damping;
          }
          tf.position.x += rb.velocity.x * dt;
          tf.position.y += rb.velocity.y * dt;
        }
      });

  const std::size_t n_col = s.colliders.size();
  if (s.neighbors.size() < n_col) {
    s.neighbors.resize(n_col);
  }

  // 3. Spatial hash broadphase using post-integration live bounds
  const float inv_cell = 1.0f / BroadphaseCellSize();
  for (std::size_t idx = 0; idx < n_col; ++idx) {
    const ColliderEntry& entry = s.colliders[idx];
    const auto& tf = registry.GetComponent<engine::ecs::Transform2DComponent>(entry.id);
    float min_x = 0.0f;
    float min_y = 0.0f;
    float max_x = 0.0f;
    float max_y = 0.0f;
    GetBounds(entry, tf.position, &min_x, &min_y, &max_x, &max_y);
    min_x -= kSpatialExpandPad;
    min_y -= kSpatialExpandPad;
    max_x += kSpatialExpandPad;
    max_y += kSpatialExpandPad;

    const int cx0 = static_cast<int>(std::floor(min_x * inv_cell));
    const int cy0 = static_cast<int>(std::floor(min_y * inv_cell));
    const int cx1 = static_cast<int>(std::floor(max_x * inv_cell));
    const int cy1 = static_cast<int>(std::floor(max_y * inv_cell));

    const long long span_x = static_cast<long long>(cx1) - static_cast<long long>(cx0) + 1;
    const long long span_y = static_cast<long long>(cy1) - static_cast<long long>(cy0) + 1;
    if (span_x <= 0 || span_y <= 0 || span_x * span_y > kMaxCellsPerCollider) {
      s.oversized.push_back(idx);
      continue;
    }

    for (int cy = cy0; cy <= cy1; ++cy) {
      for (int cx = cx0; cx <= cx1; ++cx) {
        const std::uint64_t key = PackCellKey(cx, cy);
        auto& bucket = s.grid[key];
        if (bucket.empty()) {
          s.active_cells.push_back(key);
        }
        for (const std::size_t other_idx : bucket) {
          RecordCandidatePair(idx, other_idx, s);
        }
        bucket.push_back(idx);
      }
    }
  }

  for (const std::size_t big_idx : s.oversized) {
    for (std::size_t other_idx = 0; other_idx < n_col; ++other_idx) {
      RecordCandidatePair(big_idx, other_idx, s);
    }
  }

  // 4. Detect overlapping pairs before solid push-out so solid enter/exit fires
  for (const auto& [i, j] : s.candidate_pairs) {
    const auto& a = s.colliders[i];
    const auto& b = s.colliders[j];
    if (a.id == b.id || !LayersInteract(a, b)) {
      continue;
    }
    const auto& tfa = registry.GetComponent<engine::ecs::Transform2DComponent>(a.id);
    const auto& tfb = registry.GetComponent<engine::ecs::Transform2DComponent>(b.id);
    if (!TestShapesOverlap(a, tfa.position, b, tfb.position)) {
      continue;
    }

    const bool either_trigger = a.is_trigger || b.is_trigger;
    if (!either_trigger && (a.is_one_way != b.is_one_way)) {
      const ColliderEntry& rider = a.is_one_way ? b : a;
      const ColliderEntry& plat = a.is_one_way ? a : b;
      const auto& rider_tf = a.is_one_way ? tfb : tfa;
      const auto& plat_tf = a.is_one_way ? tfa : tfb;
      float rmin_x = 0.0f, rmin_y = 0.0f, rmax_x = 0.0f, rmax_y = 0.0f;
      float pmin_x = 0.0f, pmin_y = 0.0f, pmax_x = 0.0f, pmax_y = 0.0f;
      GetBounds(rider, rider_tf.position, &rmin_x, &rmin_y, &rmax_x, &rmax_y);
      GetBounds(plat, plat_tf.position, &pmin_x, &pmin_y, &pmax_x, &pmax_y);
      const auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(rider.id);
      const float vy = (rb != nullptr) ? rb->velocity.y : 0.0f;
      if (!ShouldResolveOneWay(rider.prev_bottom, vy, rmin_x, rmax_x, rmin_y, pmin_x, pmax_x,
                               pmax_y)) {
        continue;
      }
    }
    s.current_pairs[MakePairKey(a.id, b.id)] = either_trigger;
  }

  // 5. Resolve dynamic RigidBody2D bodies against broadphase neighbors
  for (std::size_t self_idx = 0; self_idx < n_col; ++self_idx) {
    const ColliderEntry& self = s.colliders[self_idx];
    if (self.is_trigger) {
      continue;
    }
    auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(self.id);
    if (rb == nullptr || rb->is_kinematic) {
      continue;
    }
    auto& tf = registry.GetComponent<engine::ecs::Transform2DComponent>(self.id);

    for (const std::size_t other_idx : s.neighbors[self_idx]) {
      const ColliderEntry& other = s.colliders[other_idx];
      if (other.id == self.id || other.is_trigger || !LayersInteract(self, other)) {
        continue;
      }
      const auto& other_tf = registry.GetComponent<engine::ecs::Transform2DComponent>(other.id);

      if (other.is_one_way) {
        float rmin_x = 0.0f, rmin_y = 0.0f, rmax_x = 0.0f, rmax_y = 0.0f;
        float pmin_x = 0.0f, pmin_y = 0.0f, pmax_x = 0.0f, pmax_y = 0.0f;
        GetBounds(self, tf.position, &rmin_x, &rmin_y, &rmax_x, &rmax_y);
        GetBounds(other, other_tf.position, &pmin_x, &pmin_y, &pmax_x, &pmax_y);
        if (TestShapesOverlap(self, tf.position, other, other_tf.position) &&
            ShouldResolveOneWay(self.prev_bottom, rb->velocity.y, rmin_x, rmax_x, rmin_y, pmin_x,
                                pmax_x, pmax_y)) {
          const float push_up = pmax_y - rmin_y;
          if (push_up > 0.0f) {
            tf.position.y += push_up;
            rb->velocity.y = 0.0f;
          }
        }
        continue;
      }

      if (self.shape == ColliderShape::kBox && other.shape == ColliderShape::kBox) {
        const float ax = tf.position.x + self.offset.x;
        const float ay = tf.position.y + self.offset.y;
        const float bx = other_tf.position.x + other.offset.x;
        const float by = other_tf.position.y + other.offset.y;
        const float ox = std::min(ax + self.size.x, bx + other.size.x) - std::max(ax, bx);
        const float oy = std::min(ay + self.size.y, by + other.size.y) - std::max(ay, by);
        if (ox > 0.0f && oy > 0.0f) {
          if (ox < oy) {
            const float dir = (ax + self.size.x * 0.5f < bx + other.size.x * 0.5f) ? -1.0f : 1.0f;
            tf.position.x += dir * ox;
            rb->velocity.x = 0.0f;
          } else {
            const float dir = (ay + self.size.y * 0.5f < by + other.size.y * 0.5f) ? -1.0f : 1.0f;
            tf.position.y += dir * oy;
            rb->velocity.y = 0.0f;
          }
        }
      } else if (self.shape == ColliderShape::kCircle && other.shape == ColliderShape::kCircle) {
        PushOutCircleVsCircle(tf, *rb, tf.position + self.offset, self.radius,
                              other_tf.position + other.offset, other.radius);
      } else if (self.shape == ColliderShape::kCircle && other.shape == ColliderShape::kBox) {
        const float bx0 = other_tf.position.x + other.offset.x;
        const float by0 = other_tf.position.y + other.offset.y;
        engine::math::Vector2 n;
        float pen = 0.0f;
        if (ComputeCircleVsBoxPushOut(tf.position + self.offset, self.radius, bx0, by0,
                                      bx0 + other.size.x, by0 + other.size.y, &n, &pen)) {
          tf.position.x += n.x * pen;
          tf.position.y += n.y * pen;
          const float vn = rb->velocity.x * n.x + rb->velocity.y * n.y;
          if (vn < 0.0f) {
            rb->velocity.x -= n.x * vn;
            rb->velocity.y -= n.y * vn;
          }
        }
      } else if (self.shape == ColliderShape::kBox && other.shape == ColliderShape::kCircle) {
        const float bx0 = tf.position.x + self.offset.x;
        const float by0 = tf.position.y + self.offset.y;
        engine::math::Vector2 n;
        float pen = 0.0f;
        if (ComputeCircleVsBoxPushOut(other_tf.position + other.offset, other.radius, bx0, by0,
                                      bx0 + self.size.x, by0 + self.size.y, &n, &pen)) {
          // n pushes circle away from box -> push box opposite (-n)
          tf.position.x -= n.x * pen;
          tf.position.y -= n.y * pen;
          const float vn = rb->velocity.x * (-n.x) + rb->velocity.y * (-n.y);
          if (vn < 0.0f) {
            rb->velocity.x -= (-n.x) * vn;
            rb->velocity.y -= (-n.y) * vn;
          }
        }
      }
    }
  }

  // 6. Diff contact pairs and emit enter / exit entity events
  auto& prev_pairs = GetContactCache()[&registry];

  for (const auto& [key, is_trigger] : s.current_pairs) {
    if (prev_pairs.find(key) == prev_pairs.end()) {
      const auto [a, b] = UnpackPairKey(key);
      const std::string ev_name = is_trigger ? "trigger_enter" : "collision_enter";
      if (registry.IsAlive(a)) {
        registry.Events().EmitTo(a, ev_name, std::to_string(b));
      }
      if (registry.IsAlive(b)) {
        registry.Events().EmitTo(b, ev_name, std::to_string(a));
      }
    }
  }

  for (const auto& [key, is_trigger] : prev_pairs) {
    if (s.current_pairs.find(key) == s.current_pairs.end()) {
      const auto [a, b] = UnpackPairKey(key);
      const std::string ev_name = is_trigger ? "trigger_exit" : "collision_exit";
      if (registry.IsAlive(a)) {
        registry.Events().EmitTo(a, ev_name, std::to_string(b));
      }
      if (registry.IsAlive(b)) {
        registry.Events().EmitTo(b, ev_name, std::to_string(a));
      }
    }
  }

  prev_pairs = std::move(s.current_pairs);
}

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
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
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

  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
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
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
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

  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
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
  auto& mutable_reg = const_cast<engine::ecs::Registry&>(registry);
  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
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

  mutable_reg.GetView<engine::ecs::Transform2DComponent, engine::ecs::CircleCollider2DComponent>()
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
