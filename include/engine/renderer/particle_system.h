// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_PARTICLE_SYSTEM_H_
#define ENGINE_RENDERER_PARTICLE_SYSTEM_H_

#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#error \
    "Deprecated 0.1.x forwarding header disabled by ENGINE_DISABLE_DEPRECATED_SHIMS; include the canonical 0.2.0 header instead."
#endif

#include "engine/ecs/particle_system.h"
#include "engine/renderer/effects/particle_system.h"

namespace engine::renderer {

using Particle [[deprecated("Use engine::renderer::effects::Particle (removed in 0.3.0)")]] =
    engine::renderer::effects::Particle;
using ParticleEmitterConfig
    [[deprecated("Use engine::renderer::effects::ParticleEmitterConfig (removed in 0.3.0)")]] =
        engine::renderer::effects::ParticleEmitterConfig;
using ParticleEmitterComponent
    [[deprecated("Use engine::ecs::ParticleEmitterComponent (removed in 0.3.0)")]] =
        engine::ecs::ParticleEmitterComponent;
using ParticleSystem [[deprecated("Use engine::ecs::ParticleSystem (removed in 0.3.0)")]] =
    engine::ecs::ParticleSystem;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_PARTICLE_SYSTEM_H_
