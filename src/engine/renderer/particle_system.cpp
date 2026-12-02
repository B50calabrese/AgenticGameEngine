#include "engine/renderer/particle_system.h"

#include <algorithm>
#include <cmath>

#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/renderer/primitive_renderer.h"

namespace engine::renderer {

namespace {

float NextRand01(std::uint32_t* state) {
  std::uint32_t x = (*state == 0u) ? 0x9E3779B9u : *state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float RandRange(std::uint32_t* state, float min_v, float max_v) {
  return min_v + (max_v - min_v) * NextRand01(state);
}

void SpawnOne(ParticleEmitterComponent& emitter,
              const engine::math::Vector2& origin) {
  if (emitter.pool.size() < emitter.config.max_particles) {
    emitter.pool.resize(emitter.config.max_particles);
  }
  for (auto& p : emitter.pool) {
    if (!p.active) {
      const float angle = RandRange(&emitter.rng_state,
                                    emitter.config.min_angle_rad,
                                    emitter.config.max_angle_rad);
      const float speed = RandRange(&emitter.rng_state,
                                    emitter.config.min_speed,
                                    emitter.config.max_speed);
      p.position = origin;
      p.velocity = {std::cos(angle) * speed, std::sin(angle) * speed};
      p.start_color = emitter.config.start_color;
      p.end_color = emitter.config.end_color;
      p.start_size = emitter.config.start_size;
      p.end_size = emitter.config.end_size;
      p.age = 0.0f;
      p.lifetime = std::max(0.01f, RandRange(&emitter.rng_state,
                                             emitter.config.min_lifetime,
                                             emitter.config.max_lifetime));
      p.active = true;
      ++emitter.active_count;
      return;
    }
  }
}

}  // namespace

void ParticleSystem::Update(engine::ecs::Registry& registry, float dt) {
  registry.GetView<ParticleEmitterComponent>().Each(
      [&](engine::ecs::EntityId entity, ParticleEmitterComponent& emitter) {
        if (emitter.pool.size() < emitter.config.max_particles) {
          emitter.pool.resize(emitter.config.max_particles);
        }

        // Resolve world origin (prefer WorldTransform2DComponent if present)
        engine::math::Vector2 origin{0.0f, 0.0f};
        if (const auto* wt =
                registry.TryGetComponent<
                    engine::ecs::WorldTransform2DComponent>(entity)) {
          origin = wt->position;
        } else if (const auto* tf =
                       registry.TryGetComponent<
                           engine::ecs::Transform2DComponent>(entity)) {
          origin = tf->position;
        }

        // 1. Spawn queued bursts
        while (emitter.pending_burst > 0) {
          SpawnOne(emitter, origin);
          --emitter.pending_burst;
        }

        // 2. Continuous emission
        if (emitter.config.emitting && emitter.config.emit_rate > 0.0f) {
          emitter.emit_accumulator += emitter.config.emit_rate * dt;
          while (emitter.emit_accumulator >= 1.0f) {
            SpawnOne(emitter, origin);
            emitter.emit_accumulator -= 1.0f;
          }
        }

        // 3. Integrate active particles
        std::uint32_t alive = 0;
        for (auto& p : emitter.pool) {
          if (!p.active) {
            continue;
          }
          p.age += dt;
          if (p.age >= p.lifetime) {
            p.active = false;
            continue;
          }
          p.velocity.x += emitter.config.gravity.x * dt;
          p.velocity.y += emitter.config.gravity.y * dt;
          p.position.x += p.velocity.x * dt;
          p.position.y += p.velocity.y * dt;
          ++alive;
        }
        emitter.active_count = alive;
      });
}

void ParticleSystem::Render(engine::ecs::Registry& registry) {
  registry.GetView<ParticleEmitterComponent>().Each(
      [&](engine::ecs::EntityId, const ParticleEmitterComponent& emitter) {
        for (const auto& p : emitter.pool) {
          if (!p.active) {
            continue;
          }
          const float t = std::clamp(p.age / p.lifetime, 0.0f, 1.0f);
          const float size = p.start_size + (p.end_size - p.start_size) * t;
          const Color col(
              p.start_color.r + (p.end_color.r - p.start_color.r) * t,
              p.start_color.g + (p.end_color.g - p.start_color.g) * t,
              p.start_color.b + (p.end_color.b - p.start_color.b) * t,
              p.start_color.a + (p.end_color.a - p.start_color.a) * t);
          PrimitiveRenderer::DrawQuad(p.position.x - size * 0.5f,
                                      p.position.y - size * 0.5f, size, size,
                                      col);
        }
      });
}

}  // namespace engine::renderer
