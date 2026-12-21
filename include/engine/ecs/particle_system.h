#ifndef ENGINE_ECS_PARTICLE_SYSTEM_H_
#define ENGINE_ECS_PARTICLE_SYSTEM_H_

#include "engine/ecs/registry.h"
#include "engine/renderer/effects/particle_system.h"

#include <cstdint>
#include <vector>

namespace engine::ecs {

/**
 * @brief Data-driven pooled 2D particle emitter ECS component.
 */
struct ParticleEmitterComponent {
  engine::renderer::effects::ParticleEmitterConfig config;
  std::vector<engine::renderer::effects::Particle> pool;
  std::uint32_t active_count = 0;
  float emit_accumulator = 0.0f;
  std::uint32_t pending_burst = 0;
  std::uint32_t rng_state = 0x12345678u;

  /**
   * @brief Queues an immediate burst of `count` particles on the next Update().
   */
  void EmitBurst(std::uint32_t count) {
    pending_burst += count;
  }
};

/**
 * @brief Updates and renders all ParticleEmitterComponent entities in a
 * Registry, respecting WorldTransform2DComponent when attached to hierarchies.
 */
class ParticleSystem {
 public:
  static void Update(Registry& registry, float dt);
  static void Render(Registry& registry);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_PARTICLE_SYSTEM_H_
