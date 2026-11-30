#ifndef ENGINE_PHYSICS_PHYSICS_2D_H_
#define ENGINE_PHYSICS_PHYSICS_2D_H_

#include "engine/ecs/registry.h"

namespace engine::physics {

/**
 * @brief Integrates RigidBody2DComponent velocities/gravity and resolves
 *        solid AABB collisions against non-trigger BoxCollider2DComponents.
 */
void StepPhysics2D(engine::ecs::Registry& registry, float dt);

}  // namespace engine::physics

#endif  // ENGINE_PHYSICS_PHYSICS_2D_H_
