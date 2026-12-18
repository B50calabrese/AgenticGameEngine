#ifndef ENGINE_ECS_RENDER_COMPONENTS_H_
#define ENGINE_ECS_RENDER_COMPONENTS_H_

#include "engine/ecs/composite_sprite_component.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/camera_2d.h"
#include "engine/renderer/lighting_2d.h"
#include "engine/renderer/particle_system.h"

namespace engine::ecs {

// Explicit ECS-namespace aliases for renderer-owned ECS components and systems.
using engine::renderer::Camera2DComponent;
using engine::renderer::Camera2DSystem;
using engine::renderer::ParticleEmitterComponent;
using engine::renderer::ParticleSystem;
using engine::renderer::PointLight2DComponent;

}  // namespace engine::ecs

#endif  // ENGINE_ECS_RENDER_COMPONENTS_H_
