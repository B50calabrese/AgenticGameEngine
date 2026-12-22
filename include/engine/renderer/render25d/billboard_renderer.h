#ifndef ENGINE_RENDERER_RENDER25D_BILLBOARD_RENDERER_H_
#define ENGINE_RENDERER_RENDER25D_BILLBOARD_RENDERER_H_

#include "engine/math/vector2.h"
#include "engine/math/vector3.h"
#include "engine/math/vector4.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/buffer.h"
#include "engine/renderer/hal/shader.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/hal/vertex_array.h"
#include "engine/renderer/render25d/camera_3d.h"
#include "engine/renderer/render25d/static_mesh_3d.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::renderer::render25d {

/**
 * @brief Billboard facing constraint mode.
 */
enum class BillboardMode {
  kCylindrical = 0,  ///< Locks upright along world +Y; rotates around yaw toward camera.
  kSpherical,        ///< Fully faces camera plane (for orbs, fireballs, particles).
};

/**
 * @brief Computes world-space quad corners (BL, BR, TR, TL) for a billboard sprite.
 *
 * Exposed for deterministic unit testing without an OpenGL context.
 */
void ComputeBillboardCorners(const Camera3D& camera, const engine::math::Vector3& world_pos,
                             const engine::math::Vector2& world_size, BillboardMode mode,
                             std::array<engine::math::Vector3, 4>* out_corners);

/**
 * @brief Batched renderer for 2D cutout and translucent billboard sprites in 3D space.
 *
 * End() always restores GL_DEPTH_TEST OFF, depth mask ON, culling OFF, alpha blending, and
 * unbinds its shader/VAO so subsequent 2D HUD and viewmodel passes render cleanly.
 */
class BillboardRenderer {
 public:
  static constexpr std::uint32_t kMaxQuadsPerBatch = 1024;

  BillboardRenderer() = default;
  ~BillboardRenderer();

  BillboardRenderer(BillboardRenderer&& other) noexcept;
  BillboardRenderer& operator=(BillboardRenderer&& other) noexcept;

  BillboardRenderer(const BillboardRenderer&) = delete;
  BillboardRenderer& operator=(const BillboardRenderer&) = delete;

  bool Initialize();
  void Shutdown();

  bool IsInitialized() const {
    return is_initialized_;
  }

  /**
   * @brief Starts a billboard frame using the given camera, aspect ratio, and optional fog.
   */
  void Begin(const Camera3D& camera, float aspect, const FogConfig& fog = FogConfig{});

  /**
   * @brief Queues a billboard sprite centered at world_pos with world-space dimensions world_size.
   * @param uv_rect Normalized UV rectangle (u_min, v_min, u_max, v_max).
   * @param translucent If true, queues into the back-to-front depth-write-disabled pass.
   */
  void DrawBillboard(
      const std::shared_ptr<hal::Texture2D>& texture, const engine::math::Vector3& world_pos,
      const engine::math::Vector2& world_size,
      const engine::math::Vector4& uv_rect = engine::math::Vector4(0.0f, 0.0f, 1.0f, 1.0f),
      const engine::renderer::draw2d::Color& tint = engine::renderer::draw2d::Color::White(),
      BillboardMode mode = BillboardMode::kCylindrical, bool translucent = false);

  /**
   * @brief Executes queued opaque/cutout and translucent billboard passes and clears the queues.
   */
  void Flush();

  /**
   * @brief Flushes pending billboards and restores 2D-compatible OpenGL state.
   */
  void End();

  std::size_t GetQueuedOpaqueCount() const {
    return opaque_entries_.size();
  }
  std::size_t GetQueuedTranslucentCount() const {
    return translucent_entries_.size();
  }

 private:
  struct BillboardEntry {
    std::shared_ptr<hal::Texture2D> texture;
    engine::math::Vector3 world_pos;
    engine::math::Vector2 world_size;
    engine::math::Vector4 uv_rect;
    engine::math::Vector4 tint;
    BillboardMode mode = BillboardMode::kCylindrical;
    float dist_sq = 0.0f;
  };

  void FlushEntrySpan(const std::vector<BillboardEntry>& entries, bool preserve_order);
  void SubmitBatch(const std::shared_ptr<hal::Texture2D>& texture);

  bool is_initialized_ = false;
  Camera3D camera_;
  float aspect_ = 16.0f / 9.0f;
  FogConfig fog_;

  std::vector<BillboardEntry> opaque_entries_;
  std::vector<BillboardEntry> translucent_entries_;
  std::vector<Vertex3D> batch_vertices_;

  std::shared_ptr<hal::VertexArray> vertex_array_;
  std::shared_ptr<hal::VertexBuffer> vertex_buffer_;
  std::shared_ptr<hal::IndexBuffer> index_buffer_;
  std::shared_ptr<hal::Shader> shader_;
  std::shared_ptr<hal::Texture2D> white_texture_;
};

}  // namespace engine::renderer::render25d

#endif  // ENGINE_RENDERER_RENDER25D_BILLBOARD_RENDERER_H_
