#ifndef ENGINE_ECS_LIGHTING_2D_SYSTEM_H_
#define ENGINE_ECS_LIGHTING_2D_SYSTEM_H_

#include "engine/ecs/registry.h"
#include "engine/ecs/transform_components.h"
#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/effects/lighting_2d.h"

#include <vector>

namespace engine::ecs {

/**
 * @brief ECS component attaching a radial 2D point light to an entity's Transform2DComponent.
 */
struct PointLight2DComponent {
  engine::math::Vector2 offset{0.0f, 0.0f};
  engine::renderer::draw2d::Color color = engine::renderer::draw2d::Color::White();
  float radius = 160.0f;
  float intensity = 1.0f;
  float falloff = 2.0f;
  bool enabled = true;
};

/**
 * @brief Collects enabled PointLight2DComponent entities into out_lights (reusing vector capacity).
 */
void CollectLights(const Registry& registry,
                   std::vector<engine::renderer::effects::PointLight2D>* out_lights);

/**
 * @brief ECS adapter bridging PointLight2DComponent entities to LightRenderer2D.
 */
class Lighting2DSystem {
 public:
  static void RenderLightmap(engine::renderer::effects::LightRenderer2D& renderer,
                             const engine::math::Matrix4& view_projection,
                             const Registry& registry);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_LIGHTING_2D_SYSTEM_H_
