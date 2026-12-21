#ifndef ENGINE_RENDERER_OPENGL_FRAMEBUFFER_H_
#define ENGINE_RENDERER_OPENGL_FRAMEBUFFER_H_

#include "engine/renderer/hal/framebuffer.h"

#include <cstdint>
#include <memory>

namespace engine::renderer::hal {

class OpenGLFramebuffer : public Framebuffer {
 public:
  explicit OpenGLFramebuffer(const FramebufferSpecification& spec);
  ~OpenGLFramebuffer() override;

  OpenGLFramebuffer(const OpenGLFramebuffer&) = delete;
  OpenGLFramebuffer& operator=(const OpenGLFramebuffer&) = delete;

  void Bind() override;
  void Unbind() override;
  void Resize(std::uint32_t width, std::uint32_t height) override;

  std::uint32_t GetColorAttachmentRendererId() const override {
    return color_attachment_;
  }
  std::shared_ptr<Texture2D> GetColorAttachmentTexture() const override {
    return color_texture_view_;
  }
  const FramebufferSpecification& GetSpecification() const override {
    return spec_;
  }
  bool IsComplete() const override {
    return is_complete_;
  }

 private:
  void Invalidate();
  void Release();

  FramebufferSpecification spec_;
  std::uint32_t renderer_id_ = 0;
  std::uint32_t color_attachment_ = 0;
  std::uint32_t depth_attachment_ = 0;
  bool is_complete_ = false;
  std::shared_ptr<Texture2D> color_texture_view_;
};

}  // namespace engine::renderer::hal

#endif  // ENGINE_RENDERER_OPENGL_FRAMEBUFFER_H_
