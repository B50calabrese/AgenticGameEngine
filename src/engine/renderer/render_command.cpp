#include "engine/renderer/hal/render_command.h"

#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
#include <glad/glad.h>

#include <GLFW/glfw3.h>
#endif

#include "engine/core/log.h"

namespace engine::renderer::hal {

static bool s_initialized = false;
static bool s_depth_test = false;
static bool s_depth_mask = true;
static bool s_cull_face = false;

bool RenderCommand::Initialize() {
  if (s_initialized) {
    return true;
  }

#if defined(ENGINE_ENABLE_GLFW)
  int status = gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress));
  if (!status) {
    ENGINE_LOG_ERROR("Failed to initialize GLAD OpenGL loader!");
    return false;
  }
  s_initialized = true;

  auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
  auto vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
  auto renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));

  ENGINE_LOG_INFO("OpenGL Context Initialized:");
  ENGINE_LOG_INFO("  Version:  " + std::string(version ? version : "Unknown"));
  ENGINE_LOG_INFO("  Vendor:   " + std::string(vendor ? vendor : "Unknown"));
  ENGINE_LOG_INFO("  Renderer: " + std::string(renderer ? renderer : "Unknown"));

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
  s_depth_test = false;
  s_depth_mask = true;
  s_cull_face = false;
  return true;
#else
  ENGINE_LOG_WARN("RenderCommand::Initialize: Compiled without OpenGL/GLFW support.");
  return false;
#endif
}

void RenderCommand::Shutdown() {
  s_initialized = false;
  s_depth_test = false;
  s_depth_mask = true;
  s_cull_face = false;
}

bool RenderCommand::IsInitialized() {
  return s_initialized;
}

void RenderCommand::SetViewport(std::uint32_t x, std::uint32_t y, std::uint32_t width,
                                std::uint32_t height) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  glViewport(static_cast<GLint>(x), static_cast<GLint>(y), static_cast<GLsizei>(width),
             static_cast<GLsizei>(height));
#else
  (void)x;
  (void)y;
  (void)width;
  (void)height;
#endif
}

void RenderCommand::SetClearColor(const engine::renderer::draw2d::Color& color) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  glClearColor(color.r, color.g, color.b, color.a);
#else
  (void)color;
#endif
}

void RenderCommand::Clear() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_depth_mask) {
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDepthMask(GL_FALSE);
  } else {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  }
#endif
}

void RenderCommand::DrawIndexed(const std::shared_ptr<VertexArray>& vertex_array,
                                std::uint32_t index_count, std::uint32_t index_offset) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!vertex_array || !vertex_array->GetIndexBuffer()) {
    return;
  }
  vertex_array->Bind();
  std::uint32_t count = index_count != 0 ? index_count : vertex_array->GetIndexBuffer()->GetCount();
  const auto* offset_ptr = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(index_offset) *
                                                         sizeof(std::uint32_t));
  glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, offset_ptr);
#else
  (void)vertex_array;
  (void)index_count;
  (void)index_offset;
#endif
}

void RenderCommand::DrawLines(const std::shared_ptr<VertexArray>& vertex_array,
                              std::uint32_t vertex_count) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  vertex_array->Bind();
  glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertex_count));
#else
  (void)vertex_array;
  (void)vertex_count;
#endif
}

void RenderCommand::SetLineWidth(float width) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  glLineWidth(width);
#else
  (void)width;
#endif
}

void RenderCommand::SetBlendMode(BlendMode mode) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  switch (mode) {
    case BlendMode::kAlpha:
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      break;
    case BlendMode::kAdditive:
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE);
      break;
    case BlendMode::kMultiply:
      glEnable(GL_BLEND);
      glBlendFunc(GL_DST_COLOR, GL_ZERO);
      break;
    case BlendMode::kNone:
      glDisable(GL_BLEND);
      break;
  }
#else
  (void)mode;
#endif
}

void RenderCommand::SetDepthTest(bool enabled) {
  s_depth_test = enabled;
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  if (enabled) {
    glEnable(GL_DEPTH_TEST);
  } else {
    glDisable(GL_DEPTH_TEST);
  }
#endif
}

void RenderCommand::SetDepthMask(bool enabled) {
  s_depth_mask = enabled;
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  glDepthMask(enabled ? GL_TRUE : GL_FALSE);
#endif
}

void RenderCommand::SetCullFace(bool enabled) {
  s_cull_face = enabled;
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  if (enabled) {
    glEnable(GL_CULL_FACE);
  } else {
    glDisable(GL_CULL_FACE);
  }
#endif
}

bool RenderCommand::IsDepthTestEnabled() {
  return s_depth_test;
}

bool RenderCommand::IsDepthMaskEnabled() {
  return s_depth_mask;
}

bool RenderCommand::IsCullFaceEnabled() {
  return s_cull_face;
}

void RenderCommand::SetScissor(std::uint32_t x, std::uint32_t y, std::uint32_t width,
                               std::uint32_t height) {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  glEnable(GL_SCISSOR_TEST);
  glScissor(static_cast<GLint>(x), static_cast<GLint>(y), static_cast<GLsizei>(width),
            static_cast<GLsizei>(height));
#else
  (void)x;
  (void)y;
  (void)width;
  (void)height;
#endif
}

void RenderCommand::DisableScissor() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (!s_initialized) {
    return;
  }
  glDisable(GL_SCISSOR_TEST);
#endif
}

ScopedDepthCullState::ScopedDepthCullState(bool depth_test, bool depth_mask, bool cull_face)
    : prev_depth_test_(RenderCommand::IsDepthTestEnabled()),
      prev_depth_mask_(RenderCommand::IsDepthMaskEnabled()),
      prev_cull_face_(RenderCommand::IsCullFaceEnabled()) {
  RenderCommand::SetDepthTest(depth_test);
  RenderCommand::SetDepthMask(depth_mask);
  RenderCommand::SetCullFace(cull_face);
}

ScopedDepthCullState::~ScopedDepthCullState() {
  RenderCommand::SetDepthTest(prev_depth_test_);
  RenderCommand::SetDepthMask(prev_depth_mask_);
  RenderCommand::SetCullFace(prev_cull_face_);
}

}  // namespace engine::renderer::hal
