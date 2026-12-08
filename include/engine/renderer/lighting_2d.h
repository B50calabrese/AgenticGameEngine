#ifndef ENGINE_RENDERER_LIGHTING_2D_H_
#define ENGINE_RENDERER_LIGHTING_2D_H_

#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"
#include "engine/renderer/color.h"
#include "engine/renderer/framebuffer.h"
#include "engine/renderer/material.h"
#include "engine/renderer/texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine::renderer {

/**
 * @brief ECS component attaching a radial 2D point light to an entity's Transform2DComponent.
 */
struct PointLight2DComponent {
  engine::math::Vector2 offset{0.0f, 0.0f};
  Color color = Color::White();
  float radius = 160.0f;
  float intensity = 1.0f;
  float falloff = 2.0f;
  bool enabled = true;
};

/**
 * @brief Resolved world-space 2D point light descriptor for batch lightmap rendering.
 */
struct PointLight2D {
  engine::math::Vector2 position{0.0f, 0.0f};
  Color color = Color::White();
  float radius = 160.0f;
  float intensity = 1.0f;
  float falloff = 2.0f;
};

/**
 * @brief Evaluates radial light attenuation in [0, 1] for a given distance, radius, and falloff.
 */
float EvaluateLightAttenuation(float distance, float radius, float falloff);

/**
 * @brief Computes clamped RGB lighting at a 2D world point from ambient + additive point lights.
 */
Color EvaluateLightingAtPoint(const engine::math::Vector2& point, const Color& ambient,
                              const std::vector<PointLight2D>& lights);

/**
 * @brief Collects enabled PointLight2DComponent entities into out_lights (reusing vector capacity).
 */
void CollectLights(engine::ecs::Registry& registry, std::vector<PointLight2D>* out_lights);

/**
 * @brief Off-screen 2D lightmap renderer supporting ambient darkness and additive radial point
 * lights, composited multiplicatively over the lit 2D scene.
 */
class LightRenderer2D {
 public:
  LightRenderer2D() = default;
  ~LightRenderer2D() = default;

  bool Initialize(std::uint32_t width, std::uint32_t height);
  void Resize(std::uint32_t width, std::uint32_t height);
  void Shutdown();

  void SetAmbientColor(const Color& color);
  const Color& GetAmbientColor() const;

  /**
   * @brief Renders ambient color + additive point lights into the internal lightmap FBO.
   * Note: Unbinds to FBO 0 when finished; if compositing into an active scene FBO,
   * call RenderLightmap() before binding the scene FBO.
   */
  void RenderLightmap(const engine::math::Matrix4& view_projection,
                      const std::vector<PointLight2D>& lights);

  /**
   * @brief Convenience overload collecting enabled PointLight2DComponent entities from registry.
   */
  void RenderLightmap(const engine::math::Matrix4& view_projection,
                      engine::ecs::Registry& registry);

  /**
   * @brief Multiplicatively blends the lightmap texture over the currently bound render target.
   */
  void CompositeMultiply(float viewport_width, float viewport_height) const;

  std::shared_ptr<Texture2D> GetLightmapTexture() const;
  bool IsInitialized() const;

 private:
  std::shared_ptr<Framebuffer> lightmap_fbo_;
  std::shared_ptr<Material2D> light_material_;
  Color ambient_{0.15f, 0.15f, 0.22f, 1.0f};
  std::vector<PointLight2D> scratch_lights_;
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_LIGHTING_2D_H_
