#ifndef ENGINE_RENDERER_RENDER25D_STATIC_MESH_3D_H_
#define ENGINE_RENDERER_RENDER25D_STATIC_MESH_3D_H_

#include "engine/math/vector2.h"
#include "engine/math/vector3.h"
#include "engine/math/vector4.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/buffer.h"
#include "engine/renderer/hal/shader.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/hal/vertex_array.h"
#include "engine/renderer/render25d/camera_3d.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::renderer::render25d {

/**
 * @brief Interleaved vertex format shared by StaticMesh3D and BillboardRenderer.
 */
struct Vertex3D {
  engine::math::Vector3 position{0.0f, 0.0f, 0.0f};
  engine::math::Vector2 uv{0.0f, 0.0f};
  engine::math::Vector4 color{1.0f, 1.0f, 1.0f, 1.0f};
};

/**
 * @brief Optional linear distance fog configuration for 2.5D world and billboard passes.
 */
struct FogConfig {
  bool enabled = false;
  engine::renderer::draw2d::Color color{0.08f, 0.09f, 0.12f, 1.0f};
  float start = 15.0f;
  float end = 60.0f;
};

/**
 * @brief Contiguous indexed draw range sharing a single bound Texture2D.
 */
struct SubmeshSpan {
  std::shared_ptr<hal::Texture2D> texture;
  std::uint32_t index_offset = 0;
  std::uint32_t index_count = 0;
};

/**
 * @brief Baked static 3D geometry container for multi-elevation 2.5D level architecture.
 *
 * Groups interleaved AddQuad()/AddTriangle() calls by texture into minimal submesh draw spans.
 * Move-only RAII wrapper over a single VAO/VBO/IBO uploaded via Upload().
 */
class StaticMesh3D {
 public:
  StaticMesh3D() = default;
  ~StaticMesh3D();

  StaticMesh3D(StaticMesh3D&& other) noexcept;
  StaticMesh3D& operator=(StaticMesh3D&& other) noexcept;

  StaticMesh3D(const StaticMesh3D&) = delete;
  StaticMesh3D& operator=(const StaticMesh3D&) = delete;

  /**
   * @brief Clears all CPU geometry buckets, packed buffers, and uploaded GPU resources.
   */
  void Clear();

  /**
   * @brief Appends a CCW textured quad (v0=BL, v1=BR, v2=TR, v3=TL) into the texture's bucket.
   */
  void AddQuad(
      const std::shared_ptr<hal::Texture2D>& texture, const engine::math::Vector3& v0,
      const engine::math::Vector3& v1, const engine::math::Vector3& v2,
      const engine::math::Vector3& v3,
      const engine::math::Vector2& uv_min = engine::math::Vector2(0.0f, 0.0f),
      const engine::math::Vector2& uv_max = engine::math::Vector2(1.0f, 1.0f),
      const engine::renderer::draw2d::Color& color = engine::renderer::draw2d::Color::White());

  /**
   * @brief Appends a single triangle into the texture's bucket.
   */
  void AddTriangle(const std::shared_ptr<hal::Texture2D>& texture, const Vertex3D& v0,
                   const Vertex3D& v1, const Vertex3D& v2);

  /**
   * @brief Packs texture buckets into contiguous vertex/index arrays and uploads to the GPU
   * when RenderCommand is initialized.
   */
  void Upload();

  /**
   * @brief Draws all submesh spans with depth test/write enabled, restoring prior GL depth/cull
   * state before returning.
   */
  void Draw(const Camera3D& camera, float aspect, const FogConfig& fog = FogConfig{},
            bool cull_back_faces = true) const;

  bool IsUploaded() const {
    return vertex_array_ != nullptr && !submeshes_.empty();
  }
  std::size_t GetVertexCount() const {
    return packed_vertices_.size();
  }
  std::size_t GetIndexCount() const {
    return packed_indices_.size();
  }
  std::size_t GetSubmeshCount() const {
    return submeshes_.size();
  }
  const std::vector<SubmeshSpan>& GetSubmeshes() const {
    return submeshes_;
  }
  const std::vector<Vertex3D>& GetPackedVertices() const {
    return packed_vertices_;
  }
  const std::vector<std::uint32_t>& GetPackedIndices() const {
    return packed_indices_;
  }

 private:
  struct TextureBucket {
    std::shared_ptr<hal::Texture2D> texture;
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
  };

  TextureBucket& FindOrCreateBucket(const std::shared_ptr<hal::Texture2D>& texture);

  std::vector<TextureBucket> buckets_;
  std::vector<Vertex3D> packed_vertices_;
  std::vector<std::uint32_t> packed_indices_;
  std::vector<SubmeshSpan> submeshes_;

  std::shared_ptr<hal::VertexArray> vertex_array_;
  std::shared_ptr<hal::VertexBuffer> vertex_buffer_;
  std::shared_ptr<hal::IndexBuffer> index_buffer_;
  std::shared_ptr<hal::Shader> shader_;
  std::shared_ptr<hal::Texture2D> white_texture_;
};

}  // namespace engine::renderer::render25d

#endif  // ENGINE_RENDERER_RENDER25D_STATIC_MESH_3D_H_
