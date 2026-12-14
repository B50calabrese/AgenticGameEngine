#ifndef ENGINE_PHYSICS_PHYSICS_2D_H_
#define ENGINE_PHYSICS_PHYSICS_2D_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"
#include "engine/math/vector2.h"

#include <cstdint>
#include <vector>

namespace engine::physics {

/**
 * @brief Result returned by Raycast2D() spatial queries.
 */
struct RaycastHit2D {
  bool hit = false;
  engine::ecs::EntityId entity = engine::ecs::kNullEntity;
  engine::math::Vector2 point{0.0f, 0.0f};
  engine::math::Vector2 normal{0.0f, 0.0f};
  float distance = 0.0f;
};

/**
 * @brief Integrates RigidBody2DComponent velocities/gravity, resolves
 * layer/mask-filtered solid AABB collisions, and emits entity-scoped
 * `"collision_enter"`, `"collision_exit"`, `"trigger_enter"`, and
 * `"trigger_exit"` events via `registry.Events()`.
 */
void StepPhysics2D(engine::ecs::Registry& registry, float dt);

/**
 * @brief Resets cached contact pair state for `registry` (call when resetting a
 * scene without recreating the Registry).
 */
void ResetPhysicsContacts(const engine::ecs::Registry& registry);

/**
 * @brief Sets the uniform spatial-hash broadphase cell size (in world units).
 */
void SetPhysicsBroadphaseCellSize(float cell_size);
float GetPhysicsBroadphaseCellSize();

/**
 * @brief Casts a 2D ray against all BoxCollider2DComponents matching `mask`.
 */
RaycastHit2D Raycast2D(const engine::ecs::Registry& registry, const engine::math::Vector2& origin,
                       const engine::math::Vector2& direction, float max_distance,
                       std::uint32_t mask = 0xFFFFFFFFu,
                       engine::ecs::EntityId ignore = engine::ecs::kNullEntity);

/**
 * @brief Returns all entities with a BoxCollider2DComponent matching `mask`
 * that intersect the circle `(center, radius)`.
 */
std::vector<engine::ecs::EntityId> OverlapCircle(const engine::ecs::Registry& registry,
                                                 const engine::math::Vector2& center, float radius,
                                                 std::uint32_t mask = 0xFFFFFFFFu);

/**
 * @brief Returns all entities with a BoxCollider2DComponent matching `mask`
 * that overlap the axis-aligned box `[min_pt, max_pt]`.
 */
std::vector<engine::ecs::EntityId> OverlapBox(const engine::ecs::Registry& registry,
                                              const engine::math::Vector2& min_pt,
                                              const engine::math::Vector2& max_pt,
                                              std::uint32_t mask = 0xFFFFFFFFu);

}  // namespace engine::physics

#endif  // ENGINE_PHYSICS_PHYSICS_2D_H_
