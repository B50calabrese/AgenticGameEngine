#ifndef ENGINE_RENDERER_HAL_RENDER_COMMAND_H_
#define ENGINE_RENDERER_HAL_RENDER_COMMAND_H_

#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/vertex_array.h"

#include <cstdint>
#include <memory>

namespace engine::renderer::hal {

/**
 * @brief Supported GPU framebuffer blending modes.
 */
enum class BlendMode { kAlpha = 0, kAdditive, kMultiply, kNone };

/**
 * @brief Low-level rendering execution API wrapping hardware graphics context commands.
 */
class RenderCommand {
 public:
  /**
   * @brief Initializes the low-level rendering context and function pointer loader (GLAD).
   * @return True if initialized successfully, false otherwise.
   */
  static bool Initialize();

  /**
   * @brief Resets the rendering facade initialization state.
   */
  static void Shutdown();

  /**
   * @brief Sets the rendering viewport dimensions.
   */
  static void SetViewport(std::uint32_t x, std::uint32_t y, std::uint32_t width,
                          std::uint32_t height);

  /**
   * @brief Sets the clear color for the frame buffer.
   */
  static void SetClearColor(const engine::renderer::draw2d::Color& color);

  /**
   * @brief Clears the color and depth buffers.
   */
  static void Clear();

  /**
   * @brief Executes indexed drawing on the bound vertex array.
   * @param vertex_array The VAO containing vertex and index buffers.
   * @param index_count Number of indices to draw (0 = use entire index buffer count).
   * @param index_offset Starting offset in indices (not bytes) into the element buffer.
   */
  static void DrawIndexed(const std::shared_ptr<VertexArray>& vertex_array,
                          std::uint32_t index_count = 0, std::uint32_t index_offset = 0);

  /**
   * @brief Executes line strip/list drawing on the bound vertex array.
   * @param vertex_array The VAO containing vertex buffers.
   * @param vertex_count Number of vertices to draw as lines.
   */
  static void DrawLines(const std::shared_ptr<VertexArray>& vertex_array,
                        std::uint32_t vertex_count);

  /**
   * @brief Sets line width for subsequent line render commands.
   */
  static void SetLineWidth(float width);

  /**
   * @brief Configures GPU framebuffer blending state.
   */
  static void SetBlendMode(BlendMode mode);

  /**
   * @brief Enables or disables depth testing (GL_DEPTH_TEST). OFF by default for 2D rendering.
   */
  static void SetDepthTest(bool enabled);

  /**
   * @brief Enables or disables depth buffer writes (glDepthMask). ON by default.
   */
  static void SetDepthMask(bool enabled);

  /**
   * @brief Enables or disables back-face culling (GL_CULL_FACE). OFF by default.
   */
  static void SetCullFace(bool enabled);

  /**
   * @brief Returns the tracked depth-test enabled state.
   */
  static bool IsDepthTestEnabled();

  /**
   * @brief Returns the tracked depth-mask (depth write) enabled state.
   */
  static bool IsDepthMaskEnabled();

  /**
   * @brief Returns the tracked face-culling enabled state.
   */
  static bool IsCullFaceEnabled();

  /**
   * @brief Enables GL scissor clipping in bottom-left framebuffer pixel coordinates.
   * Safe no-op when renderer is uninitialized.
   */
  static void SetScissor(std::uint32_t x, std::uint32_t y, std::uint32_t width,
                         std::uint32_t height);

  /**
   * @brief Disables GL scissor clipping. Safe no-op when uninitialized.
   */
  static void DisableScissor();

  /**
   * @brief Checks if the graphics context has been successfully initialized.
   */
  static bool IsInitialized();
};

/**
 * @brief RAII scope guard saving and restoring depth-test, depth-mask, and face-culling state.
 */
class ScopedDepthCullState {
 public:
  ScopedDepthCullState(bool depth_test, bool depth_mask, bool cull_face);
  ~ScopedDepthCullState();

  ScopedDepthCullState(const ScopedDepthCullState&) = delete;
  ScopedDepthCullState& operator=(const ScopedDepthCullState&) = delete;

 private:
  bool prev_depth_test_ = false;
  bool prev_depth_mask_ = true;
  bool prev_cull_face_ = false;
};

}  // namespace engine::renderer::hal

#endif  // ENGINE_RENDERER_HAL_RENDER_COMMAND_H_
