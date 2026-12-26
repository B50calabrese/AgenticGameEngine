#include "engine/ecs/hierarchy.h"

#include "engine/ecs/components.h"

#include <cmath>
#include <utility>
#include <vector>

namespace engine::ecs {

namespace {

WorldTransform2DComponent LocalToWorld(const Transform2DComponent& local) {
  WorldTransform2DComponent w;
  w.position = local.position;
  w.scale = local.scale;
  w.rotation_radians = local.rotation_radians;
  return w;
}

WorldTransform2DComponent ComposeTransform(const WorldTransform2DComponent& parent_world,
                                           const Transform2DComponent& child_local) {
  const float sx = child_local.position.x * parent_world.scale.x;
  const float sy = child_local.position.y * parent_world.scale.y;
  const float c = std::cos(parent_world.rotation_radians);
  const float s = std::sin(parent_world.rotation_radians);

  WorldTransform2DComponent out;
  out.position.x = parent_world.position.x + (sx * c - sy * s);
  out.position.y = parent_world.position.y + (sx * s + sy * c);
  out.rotation_radians = parent_world.rotation_radians + child_local.rotation_radians;
  out.scale.x = parent_world.scale.x * child_local.scale.x;
  out.scale.y = parent_world.scale.y * child_local.scale.y;
  return out;
}

Transform2DComponent InverseComposeTransform(const WorldTransform2DComponent& parent_world,
                                             const WorldTransform2DComponent& desired_world) {
  const float dx = desired_world.position.x - parent_world.position.x;
  const float dy = desired_world.position.y - parent_world.position.y;
  const float c = std::cos(parent_world.rotation_radians);
  const float s = std::sin(parent_world.rotation_radians);

  const float ux = dx * c + dy * s;
  const float uy = -dx * s + dy * c;

  Transform2DComponent local;
  local.position.x = (std::fabs(parent_world.scale.x) > 1e-6f) ? (ux / parent_world.scale.x) : 0.0f;
  local.position.y = (std::fabs(parent_world.scale.y) > 1e-6f) ? (uy / parent_world.scale.y) : 0.0f;
  local.rotation_radians = desired_world.rotation_radians - parent_world.rotation_radians;
  local.scale.x = (std::fabs(parent_world.scale.x) > 1e-6f)
                      ? (desired_world.scale.x / parent_world.scale.x)
                      : desired_world.scale.x;
  local.scale.y = (std::fabs(parent_world.scale.y) > 1e-6f)
                      ? (desired_world.scale.y / parent_world.scale.y)
                      : desired_world.scale.y;
  return local;
}

HierarchyComponent& EnsureHierarchy(Registry& registry, EntityId entity) {
  if (auto* existing = registry.TryGetComponent<HierarchyComponent>(entity)) {
    return *existing;
  }
  return registry.AddComponent<HierarchyComponent>(entity);
}

void UnlinkFromParent(Registry& registry, EntityId child) {
  auto* child_hc = registry.TryGetComponent<HierarchyComponent>(child);
  if (child_hc == nullptr || child_hc->parent == kNullEntity) {
    return;
  }

  const EntityId parent = child_hc->parent;
  const EntityId prev = child_hc->prev_sibling;
  const EntityId next = child_hc->next_sibling;

  if (prev != kNullEntity) {
    if (auto* prev_hc = registry.TryGetComponent<HierarchyComponent>(prev)) {
      prev_hc->next_sibling = next;
    }
  }
  if (next != kNullEntity) {
    if (auto* next_hc = registry.TryGetComponent<HierarchyComponent>(next)) {
      next_hc->prev_sibling = prev;
    }
  }

  if (registry.IsAlive(parent)) {
    if (auto* parent_hc = registry.TryGetComponent<HierarchyComponent>(parent)) {
      if (parent_hc->first_child == child) {
        parent_hc->first_child = next;
      }
      if (parent_hc->last_child == child) {
        parent_hc->last_child = prev;
      }
      if (parent_hc->child_count > 0) {
        --parent_hc->child_count;
      }
    }
  }

  child_hc->parent = kNullEntity;
  child_hc->prev_sibling = kNullEntity;
  child_hc->next_sibling = kNullEntity;
}

}  // namespace

void Registry::DestroySingleEntity(EntityId entity) {
  if (!entities_.IsAlive(entity)) {
    return;
  }

  UnlinkFromParent(*this, entity);

  const auto entity_callbacks = on_entity_destroyed_;
  for (const auto& cb : entity_callbacks) {
    if (cb) {
      cb(*this, entity);
    }
  }

  events_.RemoveEntity(entity);

  for (auto& [type, pool] : pools_) {
    if (pool->Has(entity)) {
      auto sig_it = on_destroy_.find(type);
      if (sig_it != on_destroy_.end()) {
        const auto callbacks = sig_it->second;
        for (const auto& cb : callbacks) {
          if (cb) {
            cb(*this, entity);
          }
        }
      }
      pool->Remove(entity);
    }
  }
  entities_.Destroy(entity);
}

void Registry::DestroyEntity(EntityId entity) {
  if (!entities_.IsAlive(entity)) {
    return;
  }

  // Collect subtree in post-order (deepest descendants first) without mutating
  // pools mid-walk.
  std::vector<std::pair<EntityId, bool>> stack;
  std::vector<EntityId> post_order;
  stack.push_back({entity, false});

  while (!stack.empty()) {
    const auto [curr, expanded] = stack.back();
    stack.pop_back();
    if (!entities_.IsAlive(curr)) {
      continue;
    }
    if (expanded) {
      post_order.push_back(curr);
      continue;
    }
    stack.push_back({curr, true});
    const auto* hc = TryGetComponent<HierarchyComponent>(curr);
    if (hc != nullptr) {
      EntityId child = hc->first_child;
      while (child != kNullEntity) {
        stack.push_back({child, false});
        const auto* child_hc = TryGetComponent<HierarchyComponent>(child);
        child = (child_hc != nullptr) ? child_hc->next_sibling : kNullEntity;
      }
    }
  }

  for (EntityId target : post_order) {
    DestroySingleEntity(target);
  }
}

bool Hierarchy::SetParent(Registry& registry, EntityId child, EntityId parent,
                          bool keep_world_transform) {
  if (parent == kNullEntity) {
    ClearParent(registry, child, keep_world_transform);
    return true;
  }
  if (!registry.IsAlive(child) || !registry.IsAlive(parent) || child == parent) {
    return false;
  }
  if (IsDescendantOf(registry, parent, child)) {
    return false;
  }

  const EntityId current_parent = GetParent(registry, child);
  if (current_parent == parent) {
    return true;
  }

  WorldTransform2DComponent preserved_world{};
  const bool has_tf = registry.HasComponent<Transform2DComponent>(child);
  if (keep_world_transform && has_tf) {
    preserved_world = ComputeWorldTransform(registry, child);
  }

  UnlinkFromParent(registry, child);

  // Ensure both components exist before taking references (adding a second
  // component into SparseSet may reallocate the dense vector).
  EnsureHierarchy(registry, parent);
  EnsureHierarchy(registry, child);

  auto& parent_hc = registry.GetComponent<HierarchyComponent>(parent);
  auto& child_hc = registry.GetComponent<HierarchyComponent>(child);

  child_hc.parent = parent;
  child_hc.prev_sibling = parent_hc.last_child;
  child_hc.next_sibling = kNullEntity;

  if (parent_hc.last_child != kNullEntity) {
    if (auto* tail_hc = registry.TryGetComponent<HierarchyComponent>(parent_hc.last_child)) {
      tail_hc->next_sibling = child;
    }
  } else {
    parent_hc.first_child = child;
  }
  parent_hc.last_child = child;
  ++parent_hc.child_count;

  if (keep_world_transform && has_tf) {
    const WorldTransform2DComponent parent_world = ComputeWorldTransform(registry, parent);
    registry.GetComponent<Transform2DComponent>(child) =
        InverseComposeTransform(parent_world, preserved_world);
  }

  return true;
}

void Hierarchy::ClearParent(Registry& registry, EntityId child, bool keep_world_transform) {
  if (!registry.IsAlive(child)) {
    return;
  }
  if (GetParent(registry, child) == kNullEntity) {
    return;
  }

  WorldTransform2DComponent preserved_world{};
  const bool has_tf = registry.HasComponent<Transform2DComponent>(child);
  if (keep_world_transform && has_tf) {
    preserved_world = ComputeWorldTransform(registry, child);
  }

  UnlinkFromParent(registry, child);

  if (keep_world_transform && has_tf) {
    auto& tf = registry.GetComponent<Transform2DComponent>(child);
    tf.position = preserved_world.position;
    tf.scale = preserved_world.scale;
    tf.rotation_radians = preserved_world.rotation_radians;
  }
}

EntityId Hierarchy::GetParent(const Registry& registry, EntityId entity) {
  const auto* hc = registry.TryGetComponent<HierarchyComponent>(entity);
  if (hc == nullptr || !registry.IsAlive(hc->parent)) {
    return kNullEntity;
  }
  return hc->parent;
}

EntityId Hierarchy::GetRoot(const Registry& registry, EntityId entity) {
  EntityId curr = entity;
  while (curr != kNullEntity) {
    const EntityId p = GetParent(registry, curr);
    if (p == kNullEntity) {
      return curr;
    }
    curr = p;
  }
  return entity;
}

std::vector<EntityId> Hierarchy::GetChildren(const Registry& registry, EntityId entity) {
  std::vector<EntityId> result;
  const auto* hc = registry.TryGetComponent<HierarchyComponent>(entity);
  if (hc == nullptr) {
    return result;
  }
  result.reserve(hc->child_count);
  EntityId curr = hc->first_child;
  while (curr != kNullEntity) {
    if (registry.IsAlive(curr)) {
      result.push_back(curr);
    }
    const auto* child_hc = registry.TryGetComponent<HierarchyComponent>(curr);
    curr = (child_hc != nullptr) ? child_hc->next_sibling : kNullEntity;
  }
  return result;
}

bool Hierarchy::IsDescendantOf(const Registry& registry, EntityId entity, EntityId ancestor) {
  if (entity == kNullEntity || ancestor == kNullEntity) {
    return false;
  }
  EntityId curr = GetParent(registry, entity);
  while (curr != kNullEntity) {
    if (curr == ancestor) {
      return true;
    }
    curr = GetParent(registry, curr);
  }
  return false;
}

WorldTransform2DComponent Hierarchy::ComputeWorldTransform(const Registry& registry,
                                                           EntityId entity) {
  std::vector<EntityId> chain;
  EntityId curr = entity;
  while (curr != kNullEntity && registry.IsAlive(curr)) {
    chain.push_back(curr);
    curr = GetParent(registry, curr);
  }

  WorldTransform2DComponent accum{};
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    if (const auto* tf = registry.TryGetComponent<Transform2DComponent>(*it)) {
      accum = ComposeTransform(accum, *tf);
    }
  }
  return accum;
}

void TransformHierarchySystem::Update(Registry& registry) {
  struct StackItem {
    EntityId entity;
    WorldTransform2DComponent parent_world;
    bool has_parent;
  };

  static std::vector<EntityId> s_roots;
  static std::vector<StackItem> s_stack;
  s_roots.clear();
  s_stack.clear();

  registry.GetView<Transform2DComponent>().Each([&](EntityId entity, const Transform2DComponent&) {
    if (Hierarchy::GetParent(registry, entity) == kNullEntity) {
      s_roots.push_back(entity);
    }
  });

  // Also include pure grouping roots (HierarchyComponent without Transform2D)
  registry.GetView<HierarchyComponent>().Each([&](EntityId entity, const HierarchyComponent& hc) {
    if (hc.parent == kNullEntity && hc.first_child != kNullEntity &&
        !registry.HasComponent<Transform2DComponent>(entity)) {
      s_roots.push_back(entity);
    }
  });

  for (EntityId root : s_roots) {
    s_stack.push_back({root, WorldTransform2DComponent{}, false});
  }

  while (!s_stack.empty()) {
    const StackItem item = s_stack.back();
    s_stack.pop_back();
    if (!registry.IsAlive(item.entity)) {
      continue;
    }

    WorldTransform2DComponent world = item.parent_world;
    if (const auto* local = registry.TryGetComponent<Transform2DComponent>(item.entity)) {
      world = item.has_parent ? ComposeTransform(item.parent_world, *local) : LocalToWorld(*local);
      if (auto* existing = registry.TryGetComponent<WorldTransform2DComponent>(item.entity)) {
        *existing = world;
      } else {
        registry.AddComponent<WorldTransform2DComponent>(item.entity, world.position, world.scale,
                                                         world.rotation_radians);
      }
    }

    const auto* hc = registry.TryGetComponent<HierarchyComponent>(item.entity);
    if (hc != nullptr) {
      EntityId child = hc->last_child;
      while (child != kNullEntity) {
        if (registry.IsAlive(child)) {
          s_stack.push_back({child, world, true});
        }
        const auto* child_hc = registry.TryGetComponent<HierarchyComponent>(child);
        child = (child_hc != nullptr) ? child_hc->prev_sibling : kNullEntity;
      }
    }
  }

  s_roots.clear();
  s_stack.clear();
}

}  // namespace engine::ecs
