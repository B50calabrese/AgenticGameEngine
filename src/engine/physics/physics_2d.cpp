#include "engine/physics/physics_2d.h"

#include "engine/ecs/components.h"
#include "engine/physics/physics_2d_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::physics {

namespace {

using internal::ColliderEntry;
using internal::ColliderShape;
using internal::ComputeCircleVsBoxPushOut;
using internal::GetBounds;
using internal::kMaxCellsPerCollider;
using internal::kSpatialExpandPad;
using internal::LayersInteract;
using internal::PushOutCircleVsCircle;
using internal::ShouldResolveOneWay;
using internal::TestShapesOverlap;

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

struct RegistryContactEntry {
  std::weak_ptr<engine::ecs::Registry*> lifetime;
  std::unordered_map<std::uint64_t, bool> pairs;
};

std::vector<RegistryContactEntry>& GetContactEntries() {
  static std::vector<RegistryContactEntry> entries;
  return entries;
}

void PruneExpiredContactEntries() {
  auto& entries = GetContactEntries();
  entries.erase(
      std::remove_if(entries.begin(), entries.end(),
                     [](const RegistryContactEntry& entry) { return entry.lifetime.expired(); }),
      entries.end());
}

std::unordered_map<std::uint64_t, bool>& GetOrCreateContactMap(
    const engine::ecs::Registry& registry) {
  PruneExpiredContactEntries();
  auto handle = registry.LifetimeHandle();
  auto& entries = GetContactEntries();
  for (auto& entry : entries) {
    if (entry.lifetime.lock() == handle) {
      return entry.pairs;
    }
  }
  RegistryContactEntry created;
  created.lifetime = handle;
  entries.push_back(std::move(created));
  return entries.back().pairs;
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
  PruneExpiredContactEntries();
  auto handle = registry.LifetimeHandle();
  auto& entries = GetContactEntries();
  entries.erase(std::remove_if(entries.begin(), entries.end(),
                               [&](const RegistryContactEntry& entry) {
                                 return entry.lifetime.lock() == handle;
                               }),
                entries.end());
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
  auto& prev_pairs = GetOrCreateContactMap(registry);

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

}  // namespace engine::physics
