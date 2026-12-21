#include "engine/ecs/lighting_2d_system.h"

#include "engine/ecs/hierarchy.h"

namespace engine::ecs {

void CollectLights(const Registry& registry,
                   std::vector<engine::renderer::effects::PointLight2D>* out_lights) {
  if (!out_lights) {
    return;
  }
  out_lights->clear();
  registry.GetView<Transform2DComponent, PointLight2DComponent>().Each(
      [&](EntityId eid, const Transform2DComponent& tf, const PointLight2DComponent& light) {
        if (!light.enabled) {
          return;
        }
        const auto* world_tf = registry.TryGetComponent<WorldTransform2DComponent>(eid);
        const engine::math::Vector2 base_pos = world_tf ? world_tf->position : tf.position;
        engine::renderer::effects::PointLight2D resolved;
        resolved.position = base_pos + light.offset;
        resolved.color = light.color;
        resolved.radius = light.radius;
        resolved.intensity = light.intensity;
        resolved.falloff = light.falloff;
        out_lights->push_back(resolved);
      });
}

void Lighting2DSystem::RenderLightmap(engine::renderer::effects::LightRenderer2D& renderer,
                                      const engine::math::Matrix4& view_projection,
                                      const Registry& registry) {
  static thread_local std::vector<engine::renderer::effects::PointLight2D> scratch_lights;
  CollectLights(registry, &scratch_lights);
  renderer.RenderLightmap(view_projection, scratch_lights);
}

}  // namespace engine::ecs
