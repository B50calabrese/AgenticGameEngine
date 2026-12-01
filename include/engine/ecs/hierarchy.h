#ifndef ENGINE_ECS_HIERARCHY_H_
#define ENGINE_ECS_HIERARCHY_H_

#include <cstdint>
#include <vector>

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"
#include "engine/math/vector2.h"

namespace engine::ecs {

/**
 * @brief Intrusive doubly-linked sibling tree component representing parent
 * and child relationships between entities with zero per-entity heap
 * allocations.
 */
struct HierarchyComponent {
  EntityId parent = kNullEntity;
  EntityId first_child = kNullEntity;
  EntityId last_child = kNullEntity;
  EntityId next_sibling = kNullEntity;
  EntityId prev_sibling = kNullEntity;
  std::uint32_t child_count = 0;
};

/**
 * @brief World-space 2D transform computed top-down by
 * TransformHierarchySystem::Update(). Gameplay scripts mutate local
 * Transform2DComponent while renderers/queries inspect WorldTransform2DComponent.
 */
struct WorldTransform2DComponent {
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 scale{1.0f, 1.0f};
  float rotation_radians = 0.0f;
};

/**
 * @brief Static helper operations for building, querying, and traversing ECS
 * object trees.
 */
class Hierarchy {
 public:
  /**
   * @brief Attaches `child` under `parent`.
   * Rejects self-parenting, dead entities, and cycles (`parent` inside `child`
   * subtree), returning false with no mutation.
   * @param keep_world_transform If true, adjusts `child`'s local
   * Transform2DComponent so its world-space transform remains unchanged.
   */
  static bool SetParent(Registry& registry, EntityId child, EntityId parent,
                        bool keep_world_transform = false);

  /**
   * @brief Detaches `child` from its current parent so it becomes a root
   * entity.
   */
  static void ClearParent(Registry& registry, EntityId child,
                          bool keep_world_transform = false);

  static EntityId GetParent(const Registry& registry, EntityId entity);
  static EntityId GetRoot(const Registry& registry, EntityId entity);
  static std::vector<EntityId> GetChildren(const Registry& registry,
                                           EntityId entity);
  static bool IsDescendantOf(const Registry& registry, EntityId entity,
                             EntityId ancestor);

  /**
   * @brief Pre-order depth-first traversal starting at `root`.
   * If `fn(EntityId)` returns false, that entity's descendants are skipped.
   */
  template <typename Fn>
  static void VisitSubtree(const Registry& registry, EntityId root, Fn&& fn) {
    if (!registry.IsAlive(root)) {
      return;
    }
    std::vector<EntityId> stack;
    stack.push_back(root);
    while (!stack.empty()) {
      const EntityId current = stack.back();
      stack.pop_back();
      if (!registry.IsAlive(current)) {
        continue;
      }
      const auto children = GetChildren(registry, current);
      if (!fn(current)) {
        continue;
      }
      for (auto it = children.rbegin(); it != children.rend(); ++it) {
        stack.push_back(*it);
      }
    }
  }

  /**
   * @brief Computes the world-space transform of `entity` on demand by walking
   * up to its root.
   */
  static WorldTransform2DComponent ComputeWorldTransform(
      const Registry& registry, EntityId entity);
};

/**
 * @brief Propagates local Transform2DComponent values down all hierarchy trees
 * into WorldTransform2DComponent.
 */
class TransformHierarchySystem {
 public:
  static void Update(Registry& registry);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_HIERARCHY_H_
