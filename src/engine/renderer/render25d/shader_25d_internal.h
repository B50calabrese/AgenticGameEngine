#ifndef ENGINE_RENDERER_RENDER25D_SHADER_25D_INTERNAL_H_
#define ENGINE_RENDERER_RENDER25D_SHADER_25D_INTERNAL_H_

#include "engine/renderer/hal/shader.h"

#include <memory>

namespace engine::renderer::render25d::internal {

inline constexpr const char* kVertexShader25DSrc = R"glsl(
#version 330 core
layout(location = 0) in vec3 a_Pos;
layout(location = 1) in vec2 a_UV;
layout(location = 2) in vec4 a_Color;

uniform mat4 u_ViewProj;

out vec2 v_UV;
out vec4 v_Color;
out float v_FogDepth;

void main() {
  gl_Position = u_ViewProj * vec4(a_Pos, 1.0);
  v_UV = a_UV;
  v_Color = a_Color;
  v_FogDepth = gl_Position.w;
}
)glsl";

inline constexpr const char* kFragmentShader25DSrc = R"glsl(
#version 330 core
in vec2 v_UV;
in vec4 v_Color;
in float v_FogDepth;

uniform sampler2D u_Texture;
uniform float u_AlphaCutoff;
uniform vec3 u_FogColor;
uniform float u_FogStart;
uniform float u_FogEnd;
uniform int u_FogEnabled;

out vec4 FragColor;

void main() {
  vec4 tex_color = texture(u_Texture, v_UV) * v_Color;
  if (tex_color.a < u_AlphaCutoff) {
    discard;
  }
  if (u_FogEnabled != 0) {
    float fog_factor = clamp((v_FogDepth - u_FogStart) / max(u_FogEnd - u_FogStart, 0.0001), 0.0, 1.0);
    tex_color.rgb = mix(tex_color.rgb, u_FogColor, fog_factor);
  }
  FragColor = tex_color;
}
)glsl";

inline std::shared_ptr<hal::Shader> CreateShader25D() {
  auto shader = hal::Shader::Create("Render25DShader", kVertexShader25DSrc, kFragmentShader25DSrc);
  if (shader) {
    shader->Bind();
    shader->SetInt("u_Texture", 0);
    shader->SetFloat("u_AlphaCutoff", 0.1f);
    shader->SetInt("u_FogEnabled", 0);
    shader->SetFloat3("u_FogColor", 0.0f, 0.0f, 0.0f);
    shader->SetFloat("u_FogStart", 15.0f);
    shader->SetFloat("u_FogEnd", 60.0f);
    shader->Unbind();
  }
  return shader;
}

}  // namespace engine::renderer::render25d::internal

#endif  // ENGINE_RENDERER_RENDER25D_SHADER_25D_INTERNAL_H_
