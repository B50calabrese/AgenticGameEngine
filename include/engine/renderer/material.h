#ifndef ENGINE_RENDERER_MATERIAL_H_
#define ENGINE_RENDERER_MATERIAL_H_

#include "engine/math/vector2.h"
#include "engine/renderer/color.h"
#include "engine/renderer/shader.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace engine::renderer {

/**
 * @brief Built-in 2D shader material presets compatible with PrimitiveRenderer's
 * batched vertex layout.
 */
enum class MaterialPreset {
  Default = 0,
  HitFlash,    // u_FlashAmount [0..1], u_FlashColor (vec4)
  Outline,     // u_OutlineColor (vec4), u_OutlineThickness (float)
  Grayscale,   // u_Intensity [0..1]
  Dissolve,    // u_Threshold [0..1], u_EdgeColor (vec4)
  WaveDistort  // u_Time (float), u_Amplitude (float), u_Frequency (float)
};

/**
 * @brief Reusable 2D Material pairing a GPU Shader with typed uniform overrides
 * and optional file-backed hot-reload support.
 */
class Material2D {
 public:
  explicit Material2D(std::shared_ptr<Shader> shader, std::string name = "CustomMaterial");

  void SetFloat(const std::string& name, float value);
  void SetFloat2(const std::string& name, const engine::math::Vector2& value);
  void SetColor(const std::string& name, const Color& value);
  void SetInt(const std::string& name, int value);

  float GetFloat(const std::string& name, float default_val = 0.0f) const;
  int GetInt(const std::string& name, int default_val = 0) const;

  /**
   * @brief Binds the shader, uploads u_ViewProjection, texture sampler slots
   * u_Textures[0..15], and all configured custom uniforms.
   */
  void Apply(const float* view_projection) const;

  /**
   * @brief Checks file modification time for file-backed fragment shaders and
   * recompiles automatically on change.
   * @return True if the shader was reloaded.
   */
  bool ReloadIfModified();

  const std::shared_ptr<Shader>& GetShader() const {
    return shader_;
  }
  const std::string& GetName() const {
    return name_;
  }

  /**
   * @brief Creates a Material2D from one of the built-in 2D shader presets.
   */
  static std::shared_ptr<Material2D> CreatePreset(MaterialPreset preset);

  /**
   * @brief Creates a Material2D from a custom GLSL fragment shader file on disk
   * using the standard PrimitiveRenderer vertex shader.
   */
  static std::shared_ptr<Material2D> CreateFromFragmentFile(const std::string& fragment_path,
                                                            const std::string& name = "");

 private:
  std::shared_ptr<Shader> shader_;
  std::string name_;
  std::string fragment_path_;
  std::int64_t last_write_time_ = 0;

  std::unordered_map<std::string, float> float_uniforms_;
  std::unordered_map<std::string, engine::math::Vector2> vec2_uniforms_;
  std::unordered_map<std::string, Color> color_uniforms_;
  std::unordered_map<std::string, int> int_uniforms_;
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_MATERIAL_H_
