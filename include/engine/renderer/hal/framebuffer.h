#ifndef ENGINE_RENDERER_HAL_FRAMEBUFFER_H_
#define ENGINE_RENDERER_HAL_FRAMEBUFFER_H_

#include "engine/renderer/hal/texture.h"

#include <cstdint>
#include <memory>

namespace engine::renderer::hal {

/**
 * @brief Configuration specification for an off-screen Framebuffer (FBO).
 */
struct FramebufferSpecification {
  std::uint32_t width = 1280;
  std::uint32_t height = 720;
  bool swap_chain_target = false;
};

/**
 * @brief Platform-independent Framebuffer (Render Target) abstraction.
 * Enables rendering scenes to off-screen textures for post-processing,
 * picture-in-picture cameras, and editor viewport embedding.
 */
class Framebuffer {
 public:
  virtual ~Framebuffer() = default;

  /**
   * @brief Binds this framebuffer as the active render target and updates the
   * viewport to match its dimensions.
   */
  virtual void Bind() = 0;

  /**
   * @brief Unbinds this framebuffer, returning rendering to the default
   * backbuffer (FBO 0).
   */
  virtual void Unbind() = 0;

  /**
   * @brief Recreates the framebuffer attachments at the requested dimensions.
   */
  virtual void Resize(std::uint32_t width, std::uint32_t height) = 0;

  /**
   * @brief Returns the GPU renderer ID of the RGBA8 color attachment texture.
   */
  virtual std::uint32_t GetColorAttachmentRendererId() const = 0;

  /**
   * @brief Returns a Texture2D view wrapping the color attachment so it can be
   * drawn directly via PrimitiveRenderer::DrawTexturedQuad().
   */
  virtual std::shared_ptr<Texture2D> GetColorAttachmentTexture() const = 0;

  /**
   * @brief Returns the current framebuffer specification.
   */
  virtual const FramebufferSpecification& GetSpecification() const = 0;

  /**
   * @brief Returns true if the framebuffer attachments are valid and complete.
   */
  virtual bool IsComplete() const = 0;

  /**
   * @brief Factory method creating a backend-appropriate Framebuffer.
   */
  static std::shared_ptr<Framebuffer> Create(const FramebufferSpecification& spec);
};

}  // namespace engine::renderer::hal

#endif  // ENGINE_RENDERER_HAL_FRAMEBUFFER_H_
