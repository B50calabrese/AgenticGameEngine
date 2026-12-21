#ifndef ENGINE_RENDERER_EFFECTS_LIGHTING_2D_H_
#define ENGINE_RENDERER_EFFECTS_LIGHTING_2D_H_

#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/hal/framebuffer.h"
#include "engine/renderer/hal/texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine::renderer::effects {

/**
 * @brief Resolved world-space 2D point light descriptor for batch lightmap rendering.
 */
struct PointLight2D {
  engine::math::Vector2 position{0.0f, 0.0f};
  draw2d::Color color = draw2d::Color::White();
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
draw2d::Color EvaluateLightingAtPoint(const engine::math::Vector2& point,
                                      const draw2d::Color& ambient,
                                      const std::vector<PointLight2D>& lights);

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

  void SetAmbientColor(const draw2d::Color& color);
  const draw2d::Color& GetAmbientColor() const;

  /**
   * @brief Renders ambient color + additive point lights into the internal lightmap FBO.
   * Note: Unbinds to FBO 0 when finished; if compositing into an active scene FBO,
   * call RenderLightmap() before binding the scene FBO.
   */
  void RenderLightmap(const engine::math::Matrix4& view_projection,
                      const std::vector<PointLight2D>& lights);

  /**
   * @brief Multiplicatively blends the lightmap texture over the currently bound render target.
   */
  void CompositeMultiply(float viewport_width, float viewport_height) const;

  std::shared_ptr<hal::Texture2D> GetLightmapTexture() const;
  bool IsInitialized() const;

 private:
  std::shared_ptr<hal::Framebuffer> lightmap_fbo_;
  std::shared_ptr<draw2d::Material2D> light_material_;
  draw2d::Color ambient_{0.15f, 0.15f, 0.22f, 1.0f};
};

}  // namespace engine::renderer::effects

#endif  // ENGINE_RENDERER_EFFECTS_LIGHTING_2D_H_
