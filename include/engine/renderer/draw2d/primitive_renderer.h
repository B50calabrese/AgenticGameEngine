#ifndef ENGINE_RENDERER_DRAW2D_PRIMITIVE_RENDERER_H_
#define ENGINE_RENDERER_DRAW2D_PRIMITIVE_RENDERER_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/texture_atlas.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::math {
class Matrix4;
}  // namespace engine::math

namespace engine::renderer::draw2d {

/**
 * @brief Configurable draw parameters for textured sprite quads (UV sub-rect,
 * pivot, rotation around pivot, color tint, and axis flipping).
 */
struct SpriteDrawParams {
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  engine::math::Vector2 pivot{0.5f, 0.5f};
  float rotation_radians = 0.0f;
  Color tint = Color::White();
  bool flip_x = false;
  bool flip_y = false;
  bool anchor_at_pivot = false;
};

/**
 * @brief High-level batched 2D geometric primitive renderer.
 *
 * Supports fast rendering of colored quads, rotated quads, triangles,
 * lines, rectangles, and circles with automatic batching and zero per-frame heap allocations.
 */
class PrimitiveRenderer {
 public:
  struct Statistics {
    std::uint32_t draw_calls = 0;
    std::uint32_t quad_count = 0;
    std::uint32_t triangle_count = 0;
    std::uint32_t line_count = 0;
    std::uint32_t culled_quad_count = 0;

    std::uint32_t GetTotalVertexCount() const {
      return (quad_count * 4) + (triangle_count * 3) + (line_count * 2);
    }
  };

  /**
   * @brief Initializes primitive renderer resources (buffers, shaders).
   */
  static bool Initialize();

  /**
   * @brief Frees GPU resources allocated by the primitive renderer.
   */
  static void Shutdown();

  /**
   * @brief Begins a new 2D primitive rendering batch with an orthographic projection.
   *
   * @param view_width Viewport width in screen units.
   * @param view_height Viewport height in screen units.
   * @param y_down If true, (0,0) is top-left with Y pointing down; if false, (0,0) is bottom-left.
   */
  static void BeginBatch(float view_width, float view_height, bool y_down = false);

  /**
   * @brief Begins a batch using an explicit 4x4 column-major projection matrix.
   *
   * @param projection_matrix Pointer to 16 contiguous float values.
   */
  static void BeginBatch(const float* projection_matrix);

  /**
   * @brief Begins a batch using an engine Matrix4 view-projection matrix.
   */
  static void BeginBatch(const engine::math::Matrix4& view_projection);

  /**
   * @brief Finishes and flushes the current batch.
   */
  static void EndBatch();

  /**
   * @brief Forces an immediate upload and draw of accumulated primitives.
   */
  static void Flush();

  /**
   * @brief Switches the active custom 2D material for subsequent draw calls,
   * flushing pending geometry if the material changes. Pass nullptr to restore
   * the default batch shader.
   */
  static void SetMaterial(const std::shared_ptr<Material2D>& material);

  /**
   * @brief Restores the default PrimitiveRenderer shader.
   */
  static void ResetMaterial();

  /**
   * @brief Switches the active blend mode, flushing the batch only when mode
   * differs from the current active blend mode. Reset to BlendMode::kAlpha on
   * EndBatch().
   */
  static void SetBlendMode(engine::renderer::hal::BlendMode mode);
  static engine::renderer::hal::BlendMode GetBlendMode();

  /**
   * @brief Enables opt-in world-space viewport AABB culling for DrawQuad and
   * DrawTexturedQuad / DrawRegion calls.
   */
  static void SetCullBounds(const engine::math::Vector2& min_pt,
                            const engine::math::Vector2& max_pt);
  static void ClearCullBounds();
  static bool HasCullBounds();

  // --- Geometric Drawing Methods ---

  /**
   * @brief Draws a solid colored axis-aligned rectangle (quad).
   */
  static void DrawQuad(float x, float y, float width, float height, const Color& color);
  static void DrawQuad(const engine::math::Vector2& position, const engine::math::Vector2& size,
                       const Color& color);

  /**
   * @brief Draws a solid colored quad rotated around its center.
   *
   * @param x Center or origin X.
   * @param y Center or origin Y.
   * @param width Quad width.
   * @param height Quad height.
   * @param rotation_radians Angle in radians.
   * @param color Fill color.
   */
  static void DrawRotatedQuad(float x, float y, float width, float height, float rotation_radians,
                              const Color& color);
  static void DrawRotatedQuad(const engine::math::Vector2& position,
                              const engine::math::Vector2& size, float rotation_radians,
                              const Color& color);

  /**
   * @brief Draws a solid colored triangle.
   */
  static void DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3,
                           const Color& color);
  static void DrawTriangle(const engine::math::Vector2& p1, const engine::math::Vector2& p2,
                           const engine::math::Vector2& p3, const Color& color);

  /**
   * @brief Draws a line between two points.
   */
  static void DrawLine(float x1, float y1, float x2, float y2, const Color& color,
                       float line_width = 1.0f);
  static void DrawLine(const engine::math::Vector2& start, const engine::math::Vector2& end,
                       const Color& color, float line_width = 1.0f);

  /**
   * @brief Draws an unfilled rectangle outline using lines.
   */
  static void DrawRectOutline(float x, float y, float width, float height, const Color& color,
                              float line_width = 1.0f);

  /**
   * @brief Draws a filled or outlined regular circle.
   */
  static void DrawCircle(float center_x, float center_y, float radius, const Color& color,
                         std::uint32_t segments = 32);
  static void DrawCircle(const engine::math::Vector2& center, float radius, const Color& color,
                         std::uint32_t segments = 32);

  /**
   * @brief Draws a textured quad.
   */
  static void DrawTexturedQuad(const engine::math::Vector2& position,
                               const engine::math::Vector2& size,
                               const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                               const Color& tint = Color::White());

  /**
   * @brief Draws a rotated textured quad.
   */
  static void DrawTexturedQuad(const engine::math::Vector2& position,
                               const engine::math::Vector2& size,
                               const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                               float rotation_radians, const Color& tint = Color::White());

  /**
   * @brief Draws a rotated textured quad with custom UV sub-rectangle.
   */
  static void DrawTexturedQuad(const engine::math::Vector2& position,
                               const engine::math::Vector2& size,
                               const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                               const engine::math::Vector2& uv_min,
                               const engine::math::Vector2& uv_max, float rotation_radians = 0.0f,
                               const Color& tint = Color::White());

  /**
   * @brief Draws a textured quad using full SpriteDrawParams (UVs, pivot,
   * rotation around pivot, flip_x/flip_y, and tint).
   */
  static void DrawTexturedQuad(const engine::math::Vector2& position,
                               const engine::math::Vector2& size,
                               const std::shared_ptr<engine::renderer::hal::Texture2D>& texture,
                               const SpriteDrawParams& params);

  /**
   * @brief Draws a named region from a TextureAtlas. Missing regions or unloaded
   * atlas textures are safe no-ops.
   */
  static void DrawRegion(const engine::math::Vector2& position, const engine::math::Vector2& size,
                         const engine::renderer::sprites::TextureAtlas& atlas,
                         const std::string& region_name, const SpriteDrawParams& params = {});

  // --- Statistics ---
  static const Statistics& GetStats();
  static void ResetStats();

 private:
  static void FlushQuads();
  static void FlushLines();
  static void NextBatch();
};

}  // namespace engine::renderer::draw2d

#endif  // ENGINE_RENDERER_DRAW2D_PRIMITIVE_RENDERER_H_
