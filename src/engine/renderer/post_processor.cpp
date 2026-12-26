#include "engine/renderer/effects/post_processor.h"

#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/hal/shader.h"

#include <sstream>
#include <utility>

namespace engine::renderer::effects {

namespace {

constexpr const char* kPostVertexShaderSrc = R"(
#version 330 core
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_TexIndex;

uniform mat4 u_ViewProjection;

out vec4 v_Color;
out vec2 v_TexCoord;
out float v_TexIndex;

void main() {
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    v_TexIndex = a_TexIndex;
    gl_Position = u_ViewProjection * vec4(a_Position, 0.0, 1.0);
}
)";

constexpr const char* kTextureSampleHelper = R"(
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

const char* DefaultEffectName(PostProcessEffect effect) {
  switch (effect) {
    case PostProcessEffect::kVignette:
      return "Vignette";
    case PostProcessEffect::kBloom:
      return "Bloom";
    case PostProcessEffect::kCrt:
      return "CRT";
    case PostProcessEffect::kChromaticAberration:
      return "ChromaticAberration";
    case PostProcessEffect::kScreenFade:
      return "ScreenFade";
    case PostProcessEffect::kColorGrade:
      return "ColorGrade";
  }
  return "PostEffect";
}

std::string BuildEffectFragmentSource(PostProcessEffect effect) {
  std::ostringstream ss;
  ss << "#version 330 core\n"
     << "in vec4 v_Color;\n"
     << "in vec2 v_TexCoord;\n"
     << "in float v_TexIndex;\n"
     << "uniform sampler2D u_Textures[16];\n"
     << "out vec4 o_Color;\n"
     << kTextureSampleHelper << "\n";

  switch (effect) {
    case PostProcessEffect::kVignette:
      ss << "uniform float u_Intensity;\n"
         << "uniform float u_Smoothness;\n"
         << "uniform vec4 u_VignetteColor;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    vec2 centered = v_TexCoord - vec2(0.5);\n"
         << "    float dist = length(centered) * 1.41421356;\n"
         << "    float smooth_edge = max(u_Smoothness, 0.05);\n"
         << "    float vig = smoothstep(1.0 - smooth_edge, 1.0, dist) * clamp(u_Intensity, 0.0, "
            "1.0);\n"
         << "    o_Color = vec4(mix(base.rgb, u_VignetteColor.rgb, vig), base.a);\n"
         << "}\n";
      break;

    case PostProcessEffect::kBloom:
      ss << "uniform float u_Threshold;\n"
         << "uniform float u_Intensity;\n"
         << "uniform float u_Spread;\n"
         << "vec3 ExtractBright(vec3 c, float thresh) {\n"
         << "    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
         << "    float contrib = max(lum - thresh, 0.0) / max(lum, 0.0001);\n"
         << "    return c * clamp(contrib, 0.0, 1.0);\n"
         << "}\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    vec3 accum = vec3(0.0);\n"
         << "    for (int y = -1; y <= 1; ++y) {\n"
         << "        for (int x = -1; x <= 1; ++x) {\n"
         << "            vec2 off = vec2(float(x), float(y)) * u_Spread;\n"
         << "            vec3 s = SampleBatchTexture(clamp(v_TexCoord + off, 0.0, 1.0), "
            "v_TexIndex).rgb;\n"
         << "            accum += ExtractBright(s, u_Threshold);\n"
         << "        }\n"
         << "    }\n"
         << "    vec3 bloom = (accum / 9.0) * u_Intensity;\n"
         << "    o_Color = vec4(clamp(base.rgb + bloom, 0.0, 1.0), base.a);\n"
         << "}\n";
      break;

    case PostProcessEffect::kCrt:
      ss << "uniform float u_ScanlineIntensity;\n"
         << "uniform float u_Curvature;\n"
         << "uniform float u_Time;\n"
         << "void main() {\n"
         << "    vec2 uv = v_TexCoord * 2.0 - 1.0;\n"
         << "    vec2 offset = abs(uv.yx) * u_Curvature;\n"
         << "    uv = uv + uv * offset * offset;\n"
         << "    uv = uv * 0.5 + 0.5;\n"
         << "    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {\n"
         << "        o_Color = vec4(0.0, 0.0, 0.0, 1.0);\n"
         << "        return;\n"
         << "    }\n"
         << "    vec4 base = SampleBatchTexture(uv, v_TexIndex) * v_Color;\n"
         << "    float scan = sin(uv.y * 540.0 + u_Time * 4.0) * 0.5 + 0.5;\n"
         << "    float mask = 1.0 - clamp(u_ScanlineIntensity, 0.0, 1.0) * (1.0 - scan);\n"
         << "    o_Color = vec4(base.rgb * mask, base.a);\n"
         << "}\n";
      break;

    case PostProcessEffect::kChromaticAberration:
      ss << "uniform float u_Strength;\n"
         << "void main() {\n"
         << "    vec2 dir = v_TexCoord - vec2(0.5);\n"
         << "    vec2 off = dir * u_Strength;\n"
         << "    float r = SampleBatchTexture(clamp(v_TexCoord + off, 0.0, 1.0), v_TexIndex).r;\n"
         << "    vec4 g_sample = SampleBatchTexture(v_TexCoord, v_TexIndex);\n"
         << "    float b = SampleBatchTexture(clamp(v_TexCoord - off, 0.0, 1.0), v_TexIndex).b;\n"
         << "    o_Color = vec4(r, g_sample.g, b, g_sample.a) * v_Color;\n"
         << "}\n";
      break;

    case PostProcessEffect::kScreenFade:
      ss << "uniform float u_Progress;\n"
         << "uniform vec4 u_FadeColor;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    o_Color = vec4(mix(base.rgb, u_FadeColor.rgb, clamp(u_Progress, 0.0, 1.0)), "
            "base.a);\n"
         << "}\n";
      break;

    case PostProcessEffect::kColorGrade:
    default:
      ss << "uniform float u_Brightness;\n"
         << "uniform float u_Contrast;\n"
         << "uniform float u_Saturation;\n"
         << "uniform vec4 u_Tint;\n"
         << "void main() {\n"
         << "    vec4 base = SampleBatchTexture(v_TexCoord, v_TexIndex) * v_Color;\n"
         << "    vec3 c = (base.rgb - 0.5) * u_Contrast + 0.5 + u_Brightness;\n"
         << "    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
         << "    c = mix(vec3(lum), c, u_Saturation) * u_Tint.rgb;\n"
         << "    o_Color = vec4(clamp(c, 0.0, 1.0), base.a);\n"
         << "}\n";
      break;
  }

  return ss.str();
}

void DrawFullscreenTexture(const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                           float width, float height,
                           const std::shared_ptr<engine::renderer::draw2d::Material2D>& material) {
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height, false);
  if (material) {
    engine::renderer::draw2d::PrimitiveRenderer::SetMaterial(material);
  }
  engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
      {0.0f, 0.0f}, {width, height}, texture, engine::renderer::draw2d::Color::White());
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  if (material) {
    engine::renderer::draw2d::PrimitiveRenderer::ResetMaterial();
  }
}

}  // namespace

bool PostProcessor::Initialize(std::uint32_t width, std::uint32_t height) {
  if (!engine::renderer::hal::RenderCommand::IsInitialized() || width == 0 || height == 0) {
    return false;
  }

  engine::renderer::hal::FramebufferSpecification spec;
  spec.width = width;
  spec.height = height;
  ping_fbo_ = engine::renderer::hal::Framebuffer::Create(spec);
  pong_fbo_ = engine::renderer::hal::Framebuffer::Create(spec);
  if (!ping_fbo_ || !ping_fbo_->IsComplete() || !pong_fbo_ || !pong_fbo_->IsComplete()) {
    Shutdown();
    return false;
  }
  return true;
}

void PostProcessor::Resize(std::uint32_t width, std::uint32_t height) {
  if (width == 0 || height == 0) {
    return;
  }
  if (ping_fbo_) {
    const auto& spec = ping_fbo_->GetSpecification();
    if (spec.width != width || spec.height != height) {
      ping_fbo_->Resize(width, height);
    }
  }
  if (pong_fbo_) {
    const auto& spec = pong_fbo_->GetSpecification();
    if (spec.width != width || spec.height != height) {
      pong_fbo_->Resize(width, height);
    }
  }
}

void PostProcessor::Shutdown() {
  ping_fbo_.reset();
  pong_fbo_.reset();
  passes_.clear();
  active_indices_.clear();
}

std::size_t PostProcessor::AddPass(PostProcessEffect effect, const std::string& name) {
  PostProcessPass pass;
  pass.name = name.empty() ? DefaultEffectName(effect) : name;
  pass.material = CreateEffectMaterial(effect);
  pass.enabled = true;
  passes_.push_back(std::move(pass));
  return passes_.size() - 1;
}

std::size_t PostProcessor::AddCustomPass(
    std::shared_ptr<engine::renderer::draw2d::Material2D> material, const std::string& name) {
  PostProcessPass pass;
  pass.name = name;
  pass.material = std::move(material);
  pass.enabled = true;
  passes_.push_back(std::move(pass));
  return passes_.size() - 1;
}

void PostProcessor::SetPassEnabled(std::size_t index, bool enabled) {
  if (index < passes_.size()) {
    passes_[index].enabled = enabled;
  }
}

bool PostProcessor::IsPassEnabled(std::size_t index) const {
  return index < passes_.size() ? passes_[index].enabled : false;
}

PostProcessPass* PostProcessor::GetPass(std::size_t index) {
  return index < passes_.size() ? &passes_[index] : nullptr;
}

const PostProcessPass* PostProcessor::GetPass(std::size_t index) const {
  return index < passes_.size() ? &passes_[index] : nullptr;
}

std::size_t PostProcessor::GetPassCount() const {
  return passes_.size();
}

void PostProcessor::ClearPasses() {
  passes_.clear();
}

void PostProcessor::BeginScene() {
  if (!IsInitialized()) {
    return;
  }
  ping_fbo_->Bind();
  engine::renderer::hal::RenderCommand::SetClearColor(
      engine::renderer::draw2d::Color(0.0f, 0.0f, 0.0f, 1.0f));
  engine::renderer::hal::RenderCommand::Clear();
}

void PostProcessor::EndSceneAndPresent(std::uint32_t target_width, std::uint32_t target_height) {
  EndSceneAndPresent(0u, 0u, target_width, target_height);
}

void PostProcessor::EndSceneAndPresent(std::uint32_t target_x, std::uint32_t target_y,
                                       std::uint32_t target_width, std::uint32_t target_height) {
  if (!IsInitialized() || target_width == 0 || target_height == 0) {
    return;
  }

  ping_fbo_->Unbind();

  active_indices_.clear();
  for (std::size_t i = 0; i < passes_.size(); ++i) {
    if (passes_[i].enabled && passes_[i].material) {
      active_indices_.push_back(i);
    }
  }

  const float out_w = static_cast<float>(target_width);
  const float out_h = static_cast<float>(target_height);

  if (active_indices_.empty()) {
    engine::renderer::hal::RenderCommand::SetViewport(target_x, target_y, target_width,
                                                      target_height);
    engine::renderer::hal::RenderCommand::SetScissor(target_x, target_y, target_width,
                                                     target_height);
    engine::renderer::hal::RenderCommand::SetClearColor(
        engine::renderer::draw2d::Color(0.0f, 0.0f, 0.0f, 1.0f));
    engine::renderer::hal::RenderCommand::Clear();
    engine::renderer::hal::RenderCommand::DisableScissor();
    engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kNone);
    DrawFullscreenTexture(ping_fbo_->GetColorAttachmentTexture(), out_w, out_h, nullptr);
    engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kAlpha);
    return;
  }

  std::shared_ptr<engine::renderer::hal::Framebuffer> read_fbo = ping_fbo_;
  std::shared_ptr<engine::renderer::hal::Framebuffer> write_fbo = pong_fbo_;

  for (std::size_t i = 0; i < active_indices_.size(); ++i) {
    const auto& pass = passes_[active_indices_[i]];
    const bool is_last = (i + 1 == active_indices_.size());

    if (!is_last) {
      const auto& write_spec = write_fbo->GetSpecification();
      write_fbo->Bind();
      engine::renderer::hal::RenderCommand::SetClearColor(
          engine::renderer::draw2d::Color(0.0f, 0.0f, 0.0f, 1.0f));
      engine::renderer::hal::RenderCommand::Clear();
      engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kNone);
      DrawFullscreenTexture(read_fbo->GetColorAttachmentTexture(),
                            static_cast<float>(write_spec.width),
                            static_cast<float>(write_spec.height), pass.material);
      engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kAlpha);
      write_fbo->Unbind();
      std::swap(read_fbo, write_fbo);
    } else {
      engine::renderer::hal::RenderCommand::SetViewport(target_x, target_y, target_width,
                                                        target_height);
      engine::renderer::hal::RenderCommand::SetScissor(target_x, target_y, target_width,
                                                       target_height);
      engine::renderer::hal::RenderCommand::SetClearColor(
          engine::renderer::draw2d::Color(0.0f, 0.0f, 0.0f, 1.0f));
      engine::renderer::hal::RenderCommand::Clear();
      engine::renderer::hal::RenderCommand::DisableScissor();
      engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kNone);
      DrawFullscreenTexture(read_fbo->GetColorAttachmentTexture(), out_w, out_h, pass.material);
      engine::renderer::hal::RenderCommand::SetBlendMode(engine::renderer::hal::BlendMode::kAlpha);
    }
  }
}

bool PostProcessor::IsInitialized() const {
  return ping_fbo_ != nullptr && ping_fbo_->IsComplete() && pong_fbo_ != nullptr &&
         pong_fbo_->IsComplete();
}

std::shared_ptr<engine::renderer::draw2d::Material2D> PostProcessor::CreateEffectMaterial(
    PostProcessEffect effect) {
  const std::string name = DefaultEffectName(effect);
  std::shared_ptr<engine::renderer::hal::Shader> shader;
  if (engine::renderer::hal::RenderCommand::IsInitialized()) {
    shader = engine::renderer::hal::Shader::Create(name, kPostVertexShaderSrc,
                                                   BuildEffectFragmentSource(effect));
  }
  auto mat = std::make_shared<engine::renderer::draw2d::Material2D>(std::move(shader), name);

  switch (effect) {
    case PostProcessEffect::kVignette:
      mat->SetFloat("u_Intensity", 0.45f);
      mat->SetFloat("u_Smoothness", 0.45f);
      mat->SetColor("u_VignetteColor", engine::renderer::draw2d::Color::Black());
      break;
    case PostProcessEffect::kBloom:
      mat->SetFloat("u_Threshold", 0.65f);
      mat->SetFloat("u_Intensity", 0.75f);
      mat->SetFloat("u_Spread", 0.004f);
      break;
    case PostProcessEffect::kCrt:
      mat->SetFloat("u_ScanlineIntensity", 0.25f);
      mat->SetFloat("u_Curvature", 0.10f);
      mat->SetFloat("u_Time", 0.0f);
      break;
    case PostProcessEffect::kChromaticAberration:
      mat->SetFloat("u_Strength", 0.004f);
      break;
    case PostProcessEffect::kScreenFade:
      mat->SetFloat("u_Progress", 0.0f);
      mat->SetColor("u_FadeColor", engine::renderer::draw2d::Color::Black());
      break;
    case PostProcessEffect::kColorGrade:
    default:
      mat->SetFloat("u_Brightness", 0.0f);
      mat->SetFloat("u_Contrast", 1.0f);
      mat->SetFloat("u_Saturation", 1.0f);
      mat->SetColor("u_Tint", engine::renderer::draw2d::Color::White());
      break;
  }

  return mat;
}

}  // namespace engine::renderer::effects
