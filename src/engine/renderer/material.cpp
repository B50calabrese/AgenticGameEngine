#include "engine/renderer/material.h"

#include "engine/core/log.h"
#include "engine/renderer/render_command.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace engine::renderer {

namespace {

constexpr int kMaterialTextureSlots = 16;

const char* kBatchVertexShaderSrc = R"(
#version 330 core
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_TexIndex;

uniform mat4 u_ViewProjection;

out vec4 v_Color;
out vec2 v_TexCoord;
out float v_TexIndex;
out vec2 v_WorldPos;

void main() {
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    v_TexIndex = a_TexIndex;
    v_WorldPos = a_Position;
    gl_Position = u_ViewProjection * vec4(a_Position, 0.0, 1.0);
}
)";

const char* kTextureSampleHelper = R"(
vec4 SampleBatchTexture(vec2 uv, float tex_idx) {
    int idx = int(tex_idx + 0.5);
    switch (idx) {
        case 0:  return texture(u_Textures[0],  uv);
        case 1:  return texture(u_Textures[1],  uv);
        case 2:  return texture(u_Textures[2],  uv);
        case 3:  return texture(u_Textures[3],  uv);
        case 4:  return texture(u_Textures[4],  uv);
        case 5:  return texture(u_Textures[5],  uv);
        case 6:  return texture(u_Textures[6],  uv);
        case 7:  return texture(u_Textures[7],  uv);
        case 8:  return texture(u_Textures[8],  uv);
        case 9:  return texture(u_Textures[9],  uv);
        case 10: return texture(u_Textures[10], uv);
        case 11: return texture(u_Textures[11], uv);
        case 12: return texture(u_Textures[12], uv);
        case 13: return texture(u_Textures[13], uv);
        case 14: return texture(u_Textures[14], uv);
        case 15: return texture(u_Textures[15], uv);
    }
    return vec4(1.0);
}
)";

std::string BuildPresetFragmentSource(MaterialPreset preset) {
  std::ostringstream ss;
  ss << "#version 330 core\n"
     << "in vec4 v_Color;\n"
     << "in vec2 v_TexCoord;\n"
     << "in float v_TexIndex;\n"
     << "in vec2 v_WorldPos;\n"
     << "uniform sampler2D u_Textures[16];\n"
     << "out vec4 o_Color;\n"
     << kTextureSampleHelper << "\n";

  switch (preset) {
    case MaterialPreset::HitFlash:
      ss << "uniform float u_FlashAmount;\n"
         << "uniform vec4 u_FlashColor;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    vec3 mixed = mix(base.rgb, u_FlashColor.rgb, clamp(u_FlashAmount, 0.0, 1.0));\n"
         << "    o_Color = vec4(mixed, base.a);\n"
         << "}\n";
      break;
    case MaterialPreset::Outline:
      ss << "uniform vec4 u_OutlineColor;\n"
         << "uniform float u_OutlineThickness;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    float t = max(u_OutlineThickness, 0.02);\n"
         << "    float edge = step(v_TexCoord.x, t) + step(1.0 - t, v_TexCoord.x) +\n"
         << "                 step(v_TexCoord.y, t) + step(1.0 - t, v_TexCoord.y);\n"
         << "    if (edge > 0.5 && base.a > 0.05) {\n"
         << "        o_Color = vec4(u_OutlineColor.rgb, base.a * u_OutlineColor.a);\n"
         << "    } else {\n"
         << "        o_Color = base;\n"
         << "    }\n"
         << "}\n";
      break;
    case MaterialPreset::Grayscale:
      ss << "uniform float u_Intensity;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    float lum = dot(base.rgb, vec3(0.299, 0.587, 0.114));\n"
         << "    vec3 gray = vec3(lum);\n"
         << "    o_Color = vec4(mix(base.rgb, gray, clamp(u_Intensity, 0.0, 1.0)), base.a);\n"
         << "}\n";
      break;
    case MaterialPreset::Dissolve:
      ss << "uniform float u_Threshold;\n"
         << "uniform vec4 u_EdgeColor;\n"
         << "float Hash21(vec2 p) {\n"
         << "    p = fract(p * vec2(123.34, 456.21));\n"
         << "    p += dot(p, p + 45.32);\n"
         << "    return fract(p.x * p.y);\n"
         << "}\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    float n = Hash21(floor(v_TexCoord * 16.0));\n"
         << "    if (n < u_Threshold) discard;\n"
         << "    if (n < u_Threshold + 0.08) {\n"
         << "        o_Color = vec4(u_EdgeColor.rgb, base.a);\n"
         << "    } else {\n"
         << "        o_Color = base;\n"
         << "    }\n"
         << "}\n";
      break;
    case MaterialPreset::WaveDistort:
      ss << "uniform float u_Time;\n"
         << "uniform float u_Amplitude;\n"
         << "uniform float u_Frequency;\n"
         << "void main() {\n"
         << "    vec2 uv = v_TexCoord;\n"
         << "    uv.x += sin(uv.y * u_Frequency + u_Time * 6.0) * u_Amplitude;\n"
         << "    vec4 base = SampleBatchTexture(clamp(uv, 0.0, 1.0), v_TexIndex) * v_Color;\n"
         << "    float shimmer = 0.85 + 0.15 * sin(v_TexCoord.y * u_Frequency + u_Time * 8.0);\n"
         << "    o_Color = vec4(base.rgb * shimmer, base.a);\n"
         << "}\n";
      break;
    case MaterialPreset::WorldSpaceModulate:
      ss << "uniform sampler2D u_AuxTexture0;\n"
         << "uniform sampler2D u_AuxTexture1;\n"
         << "uniform int u_HasAuxTexture0;\n"
         << "uniform int u_HasAuxTexture1;\n"
         << "uniform float u_NoiseScale;\n"
         << "uniform float u_NoiseStrength;\n"
         << "uniform float u_ShadowScale;\n"
         << "uniform float u_ShadowStrength;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    vec3 rgb = base.rgb;\n"
         << "    if (u_HasAuxTexture0 != 0 && u_NoiseStrength != 0.0) {\n"
         << "        float macro = texture(u_AuxTexture0, v_WorldPos * u_NoiseScale).r;\n"
         << "        rgb *= clamp(1.0 + (macro - 0.5) * u_NoiseStrength, 0.0, 2.0);\n"
         << "    }\n"
         << "    if (u_HasAuxTexture1 != 0 && u_ShadowStrength != 0.0) {\n"
         << "        float mask = texture(u_AuxTexture1, v_WorldPos * u_ShadowScale).r;\n"
         << "        rgb *= mix(1.0, mask, clamp(u_ShadowStrength, 0.0, 1.0));\n"
         << "    }\n"
         << "    o_Color = vec4(rgb, base.a);\n"
         << "}\n";
      break;
    case MaterialPreset::UVScroll:
      ss << "uniform float u_Time;\n"
         << "uniform vec2 u_ScrollSpeed;\n"
         << "uniform float u_ShimmerAmount;\n"
         << "void main() {\n"
         << "    vec2 uv = fract(v_TexCoord + u_ScrollSpeed * u_Time);\n"
         << "    vec4 base = SampleBatchTexture(uv, v_TexIndex) * v_Color;\n"
         << "    float wave = sin(v_WorldPos.x * 0.08 + u_Time * 4.0) * 0.5 + 0.5;\n"
         << "    float shimmer = 1.0 + (wave - 0.5) * u_ShimmerAmount;\n"
         << "    o_Color = vec4(base.rgb * shimmer, base.a);\n"
         << "}\n";
      break;
    case MaterialPreset::FoliageSway:
      ss << "uniform float u_Time;\n"
         << "uniform float u_SwaySpeed;\n"
         << "uniform float u_SwayAmount;\n"
         << "void main() {\n"
         << "    float weight = clamp(v_TexCoord.y, 0.0, 1.0);\n"
         << "    float sway = sin(u_Time * u_SwaySpeed + v_WorldPos.x * 0.05) * u_SwayAmount * "
            "weight;\n"
         << "    vec2 uv = vec2(clamp(v_TexCoord.x + sway, 0.0, 1.0), v_TexCoord.y);\n"
         << "    o_Color = SampleBatchTexture(uv, v_TexIndex) * v_Color;\n"
         << "}\n";
      break;
    case MaterialPreset::Default:
    default:
      ss << "void main() {\n"
         << "    o_Color = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "}\n";
      break;
  }
  return ss.str();
}

std::string ReadTextFile(const std::string& path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    return "";
  }
  std::ostringstream ss;
  ss << file.rdbuf();
  return ss.str();
}

}  // namespace

Material2D::Material2D(std::shared_ptr<Shader> shader, std::string name)
    : shader_(std::move(shader)), name_(std::move(name)) {}

void Material2D::SetFloat(const std::string& name, float value) {
  float_uniforms_[name] = value;
}

void Material2D::SetFloat2(const std::string& name, const engine::math::Vector2& value) {
  vec2_uniforms_[name] = value;
}

void Material2D::SetColor(const std::string& name, const Color& value) {
  color_uniforms_[name] = value;
}

void Material2D::SetInt(const std::string& name, int value) {
  int_uniforms_[name] = value;
}

void Material2D::SetAuxTexture(std::uint32_t aux_slot, std::shared_ptr<Texture2D> texture) {
  if (aux_slot >= kMaxAuxTextures) {
    return;
  }
  aux_textures_[aux_slot] = std::move(texture);
}

std::shared_ptr<Texture2D> Material2D::GetAuxTexture(std::uint32_t aux_slot) const {
  if (aux_slot >= kMaxAuxTextures) {
    return nullptr;
  }
  return aux_textures_[aux_slot];
}

bool Material2D::HasAuxTextures() const {
  for (const auto& tex : aux_textures_) {
    if (tex) {
      return true;
    }
  }
  return false;
}

float Material2D::GetFloat(const std::string& name, float default_val) const {
  auto it = float_uniforms_.find(name);
  return it != float_uniforms_.end() ? it->second : default_val;
}

int Material2D::GetInt(const std::string& name, int default_val) const {
  auto it = int_uniforms_.find(name);
  return it != int_uniforms_.end() ? it->second : default_val;
}

void Material2D::Apply(const float* view_projection) const {
  if (!shader_) {
    return;
  }
  shader_->Bind();
  if (view_projection != nullptr) {
    shader_->SetMat4("u_ViewProjection", view_projection);
  }
  for (int i = 0; i < kMaterialTextureSlots; ++i) {
    shader_->SetInt("u_Textures[" + std::to_string(i) + "]", i);
  }
  if (HasAuxTextures()) {
    for (std::uint32_t slot = 0; slot < kMaxAuxTextures; ++slot) {
      const std::uint32_t gpu_unit = kAuxTextureSlotBase + slot;
      const std::string suffix = std::to_string(slot);
      shader_->SetInt("u_AuxTexture" + suffix, static_cast<int>(gpu_unit));
      const auto& aux_tex = aux_textures_[slot];
      if (aux_tex && aux_tex->IsLoaded()) {
        aux_tex->Bind(gpu_unit);
        shader_->SetInt("u_HasAuxTexture" + suffix, 1);
      } else {
        shader_->SetInt("u_HasAuxTexture" + suffix, 0);
      }
    }
  }
  for (const auto& [uname, val] : int_uniforms_) {
    shader_->SetInt(uname, val);
  }
  for (const auto& [uname, val] : float_uniforms_) {
    shader_->SetFloat(uname, val);
  }
  for (const auto& [uname, val] : vec2_uniforms_) {
    shader_->SetFloat2(uname, val.x, val.y);
  }
  for (const auto& [uname, val] : color_uniforms_) {
    shader_->SetFloat4(uname, val.r, val.g, val.b, val.a);
  }
}

bool Material2D::ReloadIfModified() {
  if (fragment_path_.empty() || !std::filesystem::exists(fragment_path_)) {
    return false;
  }
  const auto ftime = std::filesystem::last_write_time(fragment_path_);
  const std::int64_t mod_time = ftime.time_since_epoch().count();
  if (mod_time == last_write_time_) {
    return false;
  }
  const std::string frag_src = ReadTextFile(fragment_path_);
  if (frag_src.empty()) {
    return false;
  }
  auto reloaded = Shader::Create(name_, kBatchVertexShaderSrc, frag_src);
  if (!reloaded) {
    ENGINE_LOG_ERROR("[Material2D] Failed to reload shader: " + fragment_path_);
    return false;
  }
  shader_ = std::move(reloaded);
  last_write_time_ = mod_time;
  ENGINE_LOG_INFO("[Material2D] Hot-reloaded shader: " + fragment_path_);
  return true;
}

std::shared_ptr<Material2D> Material2D::CreatePreset(MaterialPreset preset) {
  std::string name = "PresetDefault";
  switch (preset) {
    case MaterialPreset::HitFlash:
      name = "PresetHitFlash";
      break;
    case MaterialPreset::Outline:
      name = "PresetOutline";
      break;
    case MaterialPreset::Grayscale:
      name = "PresetGrayscale";
      break;
    case MaterialPreset::Dissolve:
      name = "PresetDissolve";
      break;
    case MaterialPreset::WaveDistort:
      name = "PresetWaveDistort";
      break;
    case MaterialPreset::WorldSpaceModulate:
      name = "PresetWorldSpaceModulate";
      break;
    case MaterialPreset::UVScroll:
      name = "PresetUVScroll";
      break;
    case MaterialPreset::FoliageSway:
      name = "PresetFoliageSway";
      break;
    case MaterialPreset::Default:
    default:
      break;
  }

  const std::string frag = BuildPresetFragmentSource(preset);
  std::shared_ptr<Shader> shader;
  if (RenderCommand::IsInitialized()) {
    shader = Shader::Create(name, kBatchVertexShaderSrc, frag);
  }
  auto mat = std::make_shared<Material2D>(std::move(shader), name);

  // Sensible default uniforms per preset
  switch (preset) {
    case MaterialPreset::HitFlash:
      mat->SetFloat("u_FlashAmount", 0.75f);
      mat->SetColor("u_FlashColor", Color::White());
      break;
    case MaterialPreset::Outline:
      mat->SetColor("u_OutlineColor", Color(1.0f, 0.85f, 0.2f, 1.0f));
      mat->SetFloat("u_OutlineThickness", 0.08f);
      break;
    case MaterialPreset::Grayscale:
      mat->SetFloat("u_Intensity", 1.0f);
      break;
    case MaterialPreset::Dissolve:
      mat->SetFloat("u_Threshold", 0.35f);
      mat->SetColor("u_EdgeColor", Color(1.0f, 0.45f, 0.1f, 1.0f));
      break;
    case MaterialPreset::WaveDistort:
      mat->SetFloat("u_Time", 0.0f);
      mat->SetFloat("u_Amplitude", 0.04f);
      mat->SetFloat("u_Frequency", 18.0f);
      break;
    case MaterialPreset::WorldSpaceModulate:
      mat->SetFloat("u_NoiseScale", 0.004f);
      mat->SetFloat("u_NoiseStrength", 0.0f);
      mat->SetFloat("u_ShadowScale", 0.002f);
      mat->SetFloat("u_ShadowStrength", 0.0f);
      break;
    case MaterialPreset::UVScroll:
      mat->SetFloat("u_Time", 0.0f);
      mat->SetFloat2("u_ScrollSpeed", {0.0f, 0.0f});
      mat->SetFloat("u_ShimmerAmount", 0.0f);
      break;
    case MaterialPreset::FoliageSway:
      mat->SetFloat("u_Time", 0.0f);
      mat->SetFloat("u_SwaySpeed", 2.5f);
      mat->SetFloat("u_SwayAmount", 0.02f);
      break;
    case MaterialPreset::Default:
    default:
      break;
  }

  return mat;
}

std::shared_ptr<Material2D> Material2D::CreateFromFragmentFile(const std::string& fragment_path,
                                                               const std::string& name) {
  const std::string frag_src = ReadTextFile(fragment_path);
  if (frag_src.empty()) {
    ENGINE_LOG_ERROR("[Material2D] Could not read fragment shader: " + fragment_path);
    return nullptr;
  }
  const std::string mat_name = name.empty() ? fragment_path : name;
  std::shared_ptr<Shader> shader;
  if (RenderCommand::IsInitialized()) {
    shader = Shader::Create(mat_name, kBatchVertexShaderSrc, frag_src);
  }
  auto mat = std::make_shared<Material2D>(std::move(shader), mat_name);
  mat->fragment_path_ = fragment_path;
  if (std::filesystem::exists(fragment_path)) {
    mat->last_write_time_ =
        std::filesystem::last_write_time(fragment_path).time_since_epoch().count();
  }
  return mat;
}

}  // namespace engine::renderer
