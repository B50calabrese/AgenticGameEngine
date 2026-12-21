#ifndef ENGINE_RENDERER_INTERNAL_BATCH_SHADERS_H_
#define ENGINE_RENDERER_INTERNAL_BATCH_SHADERS_H_

namespace engine::renderer::internal {

inline constexpr const char* kBatchVertexShaderSrc = R"(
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

}  // namespace engine::renderer::internal

#endif  // ENGINE_RENDERER_INTERNAL_BATCH_SHADERS_H_
