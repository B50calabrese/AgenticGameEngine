#ifndef ENGINE_RENDERER_PARTICLE_SYSTEM_H_
#define ENGINE_RENDERER_PARTICLE_SYSTEM_H_

#include "engine/ecs/registry.h"
#include "engine/math/vector2.h"
#include "engine/renderer/color.h"

#include <cstdint>
#include <vector>

namespace engine::renderer {

struct Particle {
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 velocity{0.0f, 0.0f};
  Color start_color = Color::White();
  Color end_color = Color(1.0f, 1.0f, 1.0f, 0.0f);
  float start_size = 6.0f;
  float end_size = 1.0f;
  float age = 0.0f;
  float lifetime = 1.0f;
  bool active = false;
};

struct ParticleEmitterConfig {
  std::uint32_t max_particles = 256;
  float emit_rate = 0.0f;  // Particles/sec (0 = burst-only)
  bool emitting = true;

  float min_lifetime = 0.35f;
  float max_lifetime = 0.75f;
  float min_speed = 40.0f;
  float max_speed = 140.0f;
  float min_angle_rad = 0.0f;
  float max_angle_rad = 6.2831853f;  // Full 360 degrees

  engine::math::Vector2 gravity{0.0f, 0.0f};
  float start_size = 8.0f;
  float end_size = 2.0f;
  Color start_color = Color(1.0f, 0.85f, 0.3f, 1.0f);
  Color end_color = Color(1.0f, 0.25f, 0.05f, 0.0f);
};

/**
 * @brief Data-driven pooled 2D particle emitter ECS component.
 */
struct ParticleEmitterComponent {
  ParticleEmitterConfig config;
  std::vector<Particle> pool;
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
  static void Update(engine::ecs::Registry& registry, float dt);
  static void Render(engine::ecs::Registry& registry);
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_PARTICLE_SYSTEM_H_
