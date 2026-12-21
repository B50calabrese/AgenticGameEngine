#ifndef ENGINE_RENDERER_EFFECTS_PARTICLE_SYSTEM_H_
#define ENGINE_RENDERER_EFFECTS_PARTICLE_SYSTEM_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"

#include <cstdint>

namespace engine::renderer::effects {

struct Particle {
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 velocity{0.0f, 0.0f};
  draw2d::Color start_color = draw2d::Color::White();
  draw2d::Color end_color = draw2d::Color(1.0f, 1.0f, 1.0f, 0.0f);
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
  draw2d::Color start_color = draw2d::Color(1.0f, 0.85f, 0.3f, 1.0f);
  draw2d::Color end_color = draw2d::Color(1.0f, 0.25f, 0.05f, 0.0f);
};

}  // namespace engine::renderer::effects

#endif  // ENGINE_RENDERER_EFFECTS_PARTICLE_SYSTEM_H_
