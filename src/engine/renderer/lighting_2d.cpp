#include "engine/renderer/lighting_2d.h"

#include "engine/ecs/hierarchy.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/renderer/render_command.h"
#include "engine/renderer/shader.h"

#include <algorithm>
#include <cmath>

namespace engine::renderer {

namespace {

constexpr const char* kLightVertexShaderSrc = R"(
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

constexpr const char* kLightFragmentShaderSrc = R"(
#version 330 core
in vec4 v_Color;
in vec2 v_TexCoord;
in float v_TexIndex;

uniform sampler2D u_Textures[16];
uniform float u_Falloff;

out vec4 o_Color;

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

void main() {
    vec4 mask = SampleBatchTexture(v_TexCoord, v_TexIndex);
    vec2 centered = (v_TexCoord - vec2(0.5)) * 2.0;
    float dist = length(centered);
    float atten = pow(clamp(1.0 - dist, 0.0, 1.0), max(u_Falloff, 0.01)) * mask.a;
    o_Color = vec4(v_Color.rgb * mask.rgb, atten);
}
)";

}  // namespace

float EvaluateLightAttenuation(float distance, float radius, float falloff) {
  if (radius <= 0.0f || distance >= radius) {
    return 0.0f;
  }
  const float safe_dist = std::max(distance, 0.0f);
  const float t = std::clamp(1.0f - (safe_dist / radius), 0.0f, 1.0f);
  return std::pow(t, std::max(falloff, 0.01f));
}

Color EvaluateLightingAtPoint(const engine::math::Vector2& point, const Color& ambient,
                              const std::vector<PointLight2D>& lights) {
  float r = ambient.r;
  float g = ambient.g;
  float b = ambient.b;

  for (const auto& light : lights) {
    if (light.radius <= 0.0f || light.intensity <= 0.0f) {
      continue;
    }
    const float dx = point.x - light.position.x;
    const float dy = point.y - light.position.y;
    const float dist = std::sqrt(dx * dx + dy * dy);
    const float atten = EvaluateLightAttenuation(dist, light.radius, light.falloff);
    const float contribution = light.intensity * atten;
    r += light.color.r * contribution;
    g += light.color.g * contribution;
    b += light.color.b * contribution;
  }

  return Color(std::clamp(r, 0.0f, 1.0f), std::clamp(g, 0.0f, 1.0f), std::clamp(b, 0.0f, 1.0f),
               1.0f);
}

void CollectLights(engine::ecs::Registry& registry, std::vector<PointLight2D>* out_lights) {
  if (!out_lights) {
    return;
  }
  out_lights->clear();
  registry.GetView<engine::ecs::Transform2DComponent, PointLight2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const PointLight2DComponent& light) {
        if (!light.enabled) {
          return;
        }
        const auto* world_tf =
            registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(eid);
        const engine::math::Vector2 base_pos = world_tf ? world_tf->position : tf.position;
        PointLight2D resolved;
        resolved.position = base_pos + light.offset;
        resolved.color = light.color;
        resolved.radius = light.radius;
        resolved.intensity = light.intensity;
        resolved.falloff = light.falloff;
        out_lights->push_back(resolved);
      });
}

bool LightRenderer2D::Initialize(std::uint32_t width, std::uint32_t height) {
  if (!RenderCommand::IsInitialized() || width == 0 || height == 0) {
    return false;
  }

  FramebufferSpecification spec;
  spec.width = width;
  spec.height = height;
  lightmap_fbo_ = Framebuffer::Create(spec);
  if (!lightmap_fbo_ || !lightmap_fbo_->IsComplete()) {
    lightmap_fbo_.reset();
    return false;
  }

  auto shader = Shader::Create("PointLight2D", kLightVertexShaderSrc, kLightFragmentShaderSrc);
  if (!shader) {
    lightmap_fbo_.reset();
    return false;
  }
  light_material_ = std::make_shared<Material2D>(std::move(shader), "PointLight2D");
  light_material_->SetFloat("u_Falloff", 2.0f);
  return true;
}

void LightRenderer2D::Resize(std::uint32_t width, std::uint32_t height) {
  if (!lightmap_fbo_ || width == 0 || height == 0) {
    return;
  }
  const auto& spec = lightmap_fbo_->GetSpecification();
  if (spec.width != width || spec.height != height) {
    lightmap_fbo_->Resize(width, height);
  }
}

void LightRenderer2D::Shutdown() {
  light_material_.reset();
  lightmap_fbo_.reset();
}

void LightRenderer2D::SetAmbientColor(const Color& color) {
  ambient_ = color;
}

const Color& LightRenderer2D::GetAmbientColor() const {
  return ambient_;
}

void LightRenderer2D::RenderLightmap(const engine::math::Matrix4& view_projection,
                                     const std::vector<PointLight2D>& lights) {
  if (!IsInitialized()) {
    return;
  }

  lightmap_fbo_->Bind();
  RenderCommand::SetClearColor(Color(ambient_.r, ambient_.g, ambient_.b, 1.0f));
  RenderCommand::Clear();

  RenderCommand::SetBlendMode(BlendMode::kAdditive);
  PrimitiveRenderer::BeginBatch(view_projection);
  PrimitiveRenderer::SetMaterial(light_material_);

  float current_falloff = light_material_->GetFloat("u_Falloff", 2.0f);
  for (const auto& light : lights) {
    if (light.radius <= 0.0f || light.intensity <= 0.0f) {
      continue;
    }
    if (std::abs(light.falloff - current_falloff) > 1e-4f) {
      PrimitiveRenderer::EndBatch();
      PrimitiveRenderer::BeginBatch(view_projection);
      light_material_->SetFloat("u_Falloff", light.falloff);
      current_falloff = light.falloff;
    }
    const Color scaled(light.color.r * light.intensity, light.color.g * light.intensity,
                       light.color.b * light.intensity, 1.0f);
    PrimitiveRenderer::DrawQuad(light.position.x - light.radius, light.position.y - light.radius,
                                light.radius * 2.0f, light.radius * 2.0f, scaled);
  }

  PrimitiveRenderer::EndBatch();
  PrimitiveRenderer::ResetMaterial();
  RenderCommand::SetBlendMode(BlendMode::kAlpha);
  lightmap_fbo_->Unbind();
}

void LightRenderer2D::RenderLightmap(const engine::math::Matrix4& view_projection,
                                     engine::ecs::Registry& registry) {
  CollectLights(registry, &scratch_lights_);
  RenderLightmap(view_projection, scratch_lights_);
}

void LightRenderer2D::CompositeMultiply(float viewport_width, float viewport_height) const {
  if (!IsInitialized() || viewport_width <= 0.0f || viewport_height <= 0.0f) {
    return;
  }

  RenderCommand::SetBlendMode(BlendMode::kMultiply);
  PrimitiveRenderer::BeginBatch(viewport_width, viewport_height, false);
  PrimitiveRenderer::DrawTexturedQuad({0.0f, 0.0f}, {viewport_width, viewport_height},
                                      lightmap_fbo_->GetColorAttachmentTexture(), Color::White());
  PrimitiveRenderer::EndBatch();
  RenderCommand::SetBlendMode(BlendMode::kAlpha);
}

std::shared_ptr<Texture2D> LightRenderer2D::GetLightmapTexture() const {
  return lightmap_fbo_ ? lightmap_fbo_->GetColorAttachmentTexture() : nullptr;
}

bool LightRenderer2D::IsInitialized() const {
  return lightmap_fbo_ != nullptr && lightmap_fbo_->IsComplete() && light_material_ != nullptr;
}

}  // namespace engine::renderer
