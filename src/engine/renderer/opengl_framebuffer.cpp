#include "engine/renderer/opengl_framebuffer.h"

#include "engine/core/log.h"

#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
#include <glad/glad.h>
#endif

namespace engine::renderer::hal {

namespace {

constexpr std::uint32_t kMaxFramebufferSize = 8192;

/**
 * @brief Lightweight non-owning Texture2D adapter around an FBO color
 * attachment so PrimitiveRenderer::DrawTexturedQuad() can sample it directly.
 */
class FramebufferColorTexture : public Texture2D {
 public:
  FramebufferColorTexture(std::uint32_t renderer_id, std::uint32_t width, std::uint32_t height)
      : renderer_id_(renderer_id), width_(width), height_(height) {
    spec_.width = width;
    spec_.height = height;
    spec_.format = TextureFormat::RGBA8;
    spec_.generate_mips = false;
  }

  const TextureSpecification& GetSpecification() const override {
    return spec_;
  }
  std::uint32_t GetWidth() const override {
    return width_;
  }
  std::uint32_t GetHeight() const override {
    return height_;
  }
  std::uint32_t GetRendererId() const override {
    return renderer_id_;
  }
  const std::string& GetPath() const override {
    return path_;
  }

  void SetData(const void*, std::uint32_t) override {}

  void Bind(std::uint32_t slot) const override {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, renderer_id_);
#else
    (void)slot;
#endif
  }

  bool IsLoaded() const override {
    return renderer_id_ != 0;
  }

  bool operator==(const Texture2D& other) const override {
    return renderer_id_ == other.GetRendererId();
  }

 private:
  TextureSpecification spec_;
  std::string path_ = "<framebuffer_color>";
  std::uint32_t renderer_id_ = 0;
  std::uint32_t width_ = 0;
  std::uint32_t height_ = 0;
};

}  // namespace

std::shared_ptr<Framebuffer> Framebuffer::Create(const FramebufferSpecification& spec) {
  return std::make_shared<OpenGLFramebuffer>(spec);
}

OpenGLFramebuffer::OpenGLFramebuffer(const FramebufferSpecification& spec) : spec_(spec) {
  Invalidate();
}

OpenGLFramebuffer::~OpenGLFramebuffer() {
  Release();
}

void OpenGLFramebuffer::Release() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (renderer_id_ != 0) {
    glDeleteFramebuffers(1, &renderer_id_);
    renderer_id_ = 0;
  }
  if (color_attachment_ != 0) {
    glDeleteTextures(1, &color_attachment_);
    color_attachment_ = 0;
  }
  if (depth_attachment_ != 0) {
    glDeleteRenderbuffers(1, &depth_attachment_);
    depth_attachment_ = 0;
  }
#else
  renderer_id_ = 0;
  color_attachment_ = 0;
  depth_attachment_ = 0;
#endif
  color_texture_view_.reset();
  is_complete_ = false;
}

void OpenGLFramebuffer::Invalidate() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (glGenFramebuffers == nullptr) {
    is_complete_ = false;
    return;
  }

  Release();

  if (spec_.width == 0 || spec_.height == 0 || spec_.width > kMaxFramebufferSize ||
      spec_.height > kMaxFramebufferSize) {
    ENGINE_LOG_ERROR("[Framebuffer] Invalid dimensions for resize/creation.");
    return;
  }

  glGenFramebuffers(1, &renderer_id_);
  glBindFramebuffer(GL_FRAMEBUFFER, renderer_id_);

  // Color attachment (RGBA8 texture)
  glGenTextures(1, &color_attachment_);
  glBindTexture(GL_TEXTURE_2D, color_attachment_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(spec_.width),
               static_cast<GLsizei>(spec_.height), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_attachment_, 0);

  // Depth + stencil renderbuffer attachment
  glGenRenderbuffers(1, &depth_attachment_);
  glBindRenderbuffer(GL_RENDERBUFFER, depth_attachment_);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(spec_.width),
                        static_cast<GLsizei>(spec_.height));
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                            depth_attachment_);

  const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  is_complete_ = (status == GL_FRAMEBUFFER_COMPLETE);
  if (!is_complete_) {
    ENGINE_LOG_ERROR("[Framebuffer] Framebuffer is incomplete!");
  } else {
    color_texture_view_ =
        std::make_shared<FramebufferColorTexture>(color_attachment_, spec_.width, spec_.height);
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
#else
  Release();
#endif
}

void OpenGLFramebuffer::Bind() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (renderer_id_ == 0) {
    return;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, renderer_id_);
  glViewport(0, 0, static_cast<GLsizei>(spec_.width), static_cast<GLsizei>(spec_.height));
#endif
}

void OpenGLFramebuffer::Unbind() {
#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)
  if (glBindFramebuffer == nullptr) {
    return;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
#endif
}

void OpenGLFramebuffer::Resize(std::uint32_t width, std::uint32_t height) {
  if (width == 0 || height == 0 || width > kMaxFramebufferSize || height > kMaxFramebufferSize) {
    return;
  }
  spec_.width = width;
  spec_.height = height;
  Invalidate();
}

}  // namespace engine::renderer::hal
