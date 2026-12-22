#include "engine/renderer/render25d/static_mesh_3d.h"

#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/render25d/shader_25d_internal.h"

#include <utility>

namespace engine::renderer::render25d {

namespace {

static_assert(sizeof(Vertex3D) == 9 * sizeof(float), "Vertex3D layout must be tightly packed");

engine::math::Vector4 ColorToVec4(const engine::renderer::draw2d::Color& color) {
  return engine::math::Vector4(color.r, color.g, color.b, color.a);
}

std::shared_ptr<hal::Texture2D> CreateWhiteFallbackTexture() {
  hal::TextureSpecification spec;
  spec.width = 1;
  spec.height = 1;
  spec.format = hal::TextureFormat::RGBA8;
  spec.generate_mips = false;
  spec.filter = hal::TextureFilter::kNearest;
  spec.wrap = hal::TextureWrap::kClampToEdge;
  auto texture = hal::Texture2D::Create(spec);
  if (texture) {
    const std::uint32_t white = 0xFFFFFFFFu;
    texture->SetData(&white, sizeof(white));
  }
  return texture;
}

}  // namespace

StaticMesh3D::~StaticMesh3D() {
  vertex_array_.reset();
  vertex_buffer_.reset();
  index_buffer_.reset();
  shader_.reset();
  white_texture_.reset();
}

StaticMesh3D::StaticMesh3D(StaticMesh3D&& other) noexcept
    : buckets_(std::move(other.buckets_)),
      packed_vertices_(std::move(other.packed_vertices_)),
      packed_indices_(std::move(other.packed_indices_)),
      submeshes_(std::move(other.submeshes_)),
      vertex_array_(std::move(other.vertex_array_)),
      vertex_buffer_(std::move(other.vertex_buffer_)),
      index_buffer_(std::move(other.index_buffer_)),
      shader_(std::move(other.shader_)),
      white_texture_(std::move(other.white_texture_)) {
  other.Clear();
}

StaticMesh3D& StaticMesh3D::operator=(StaticMesh3D&& other) noexcept {
  if (this == &other) {
    return *this;
  }
  buckets_ = std::move(other.buckets_);
  packed_vertices_ = std::move(other.packed_vertices_);
  packed_indices_ = std::move(other.packed_indices_);
  submeshes_ = std::move(other.submeshes_);
  vertex_array_ = std::move(other.vertex_array_);
  vertex_buffer_ = std::move(other.vertex_buffer_);
  index_buffer_ = std::move(other.index_buffer_);
  shader_ = std::move(other.shader_);
  white_texture_ = std::move(other.white_texture_);
  other.Clear();
  return *this;
}

void StaticMesh3D::Clear() {
  buckets_.clear();
  packed_vertices_.clear();
  packed_indices_.clear();
  submeshes_.clear();
  vertex_array_.reset();
  vertex_buffer_.reset();
  index_buffer_.reset();
  shader_.reset();
  white_texture_.reset();
}

StaticMesh3D::TextureBucket& StaticMesh3D::FindOrCreateBucket(
    const std::shared_ptr<hal::Texture2D>& texture) {
  for (auto& bucket : buckets_) {
    if (bucket.texture.get() == texture.get()) {
      return bucket;
    }
  }
  TextureBucket created;
  created.texture = texture;
  buckets_.push_back(std::move(created));
  return buckets_.back();
}

void StaticMesh3D::AddQuad(const std::shared_ptr<hal::Texture2D>& texture,
                           const engine::math::Vector3& v0, const engine::math::Vector3& v1,
                           const engine::math::Vector3& v2, const engine::math::Vector3& v3,
                           const engine::math::Vector2& uv_min, const engine::math::Vector2& uv_max,
                           const engine::renderer::draw2d::Color& color) {
  auto& bucket = FindOrCreateBucket(texture);
  const std::uint32_t base = static_cast<std::uint32_t>(bucket.vertices.size());
  const auto tint = ColorToVec4(color);

  bucket.vertices.push_back(Vertex3D{v0, {uv_min.x, uv_min.y}, tint});
  bucket.vertices.push_back(Vertex3D{v1, {uv_max.x, uv_min.y}, tint});
  bucket.vertices.push_back(Vertex3D{v2, {uv_max.x, uv_max.y}, tint});
  bucket.vertices.push_back(Vertex3D{v3, {uv_min.x, uv_max.y}, tint});

  bucket.indices.push_back(base + 0);
  bucket.indices.push_back(base + 1);
  bucket.indices.push_back(base + 2);
  bucket.indices.push_back(base + 2);
  bucket.indices.push_back(base + 3);
  bucket.indices.push_back(base + 0);
}

void StaticMesh3D::AddTriangle(const std::shared_ptr<hal::Texture2D>& texture, const Vertex3D& v0,
                               const Vertex3D& v1, const Vertex3D& v2) {
  auto& bucket = FindOrCreateBucket(texture);
  const std::uint32_t base = static_cast<std::uint32_t>(bucket.vertices.size());

  bucket.vertices.push_back(v0);
  bucket.vertices.push_back(v1);
  bucket.vertices.push_back(v2);

  bucket.indices.push_back(base + 0);
  bucket.indices.push_back(base + 1);
  bucket.indices.push_back(base + 2);
}

void StaticMesh3D::Upload() {
  packed_vertices_.clear();
  packed_indices_.clear();
  submeshes_.clear();

  std::size_t total_vertices = 0;
  std::size_t total_indices = 0;
  for (const auto& bucket : buckets_) {
    total_vertices += bucket.vertices.size();
    total_indices += bucket.indices.size();
  }
  packed_vertices_.reserve(total_vertices);
  packed_indices_.reserve(total_indices);
  submeshes_.reserve(buckets_.size());

  for (const auto& bucket : buckets_) {
    if (bucket.indices.empty()) {
      continue;
    }
    const std::uint32_t base_vertex = static_cast<std::uint32_t>(packed_vertices_.size());
    const std::uint32_t index_offset = static_cast<std::uint32_t>(packed_indices_.size());

    packed_vertices_.insert(packed_vertices_.end(), bucket.vertices.begin(), bucket.vertices.end());
    for (std::uint32_t idx : bucket.indices) {
      packed_indices_.push_back(base_vertex + idx);
    }

    SubmeshSpan span;
    span.texture = bucket.texture;
    span.index_offset = index_offset;
    span.index_count = static_cast<std::uint32_t>(bucket.indices.size());
    submeshes_.push_back(std::move(span));
  }

  if (packed_indices_.empty() || !hal::RenderCommand::IsInitialized()) {
    vertex_array_.reset();
    vertex_buffer_.reset();
    index_buffer_.reset();
    return;
  }

  vertex_array_ = hal::VertexArray::Create();
  vertex_buffer_ = hal::VertexBuffer::Create(
      packed_vertices_.data(),
      static_cast<std::uint32_t>(packed_vertices_.size() * sizeof(Vertex3D)));
  vertex_buffer_->SetLayout(hal::BufferLayout{
      {hal::ShaderDataType::Float3, "a_Pos"},
      {hal::ShaderDataType::Float2, "a_UV"},
      {hal::ShaderDataType::Float4, "a_Color"},
  });
  vertex_array_->AddVertexBuffer(vertex_buffer_);

  index_buffer_ = hal::IndexBuffer::Create(packed_indices_.data(),
                                           static_cast<std::uint32_t>(packed_indices_.size()));
  vertex_array_->SetIndexBuffer(index_buffer_);

  if (!shader_) {
    shader_ = internal::CreateShader25D();
  }
  if (!white_texture_) {
    white_texture_ = CreateWhiteFallbackTexture();
  }
}

void StaticMesh3D::Draw(const Camera3D& camera, float aspect, const FogConfig& fog,
                        bool cull_back_faces) const {
  if (!IsUploaded() || !hal::RenderCommand::IsInitialized() || !shader_ || submeshes_.empty()) {
    return;
  }

  hal::ScopedDepthCullState depth_guard(true, true, cull_back_faces);

  const auto view_proj = camera.GetViewProjectionMatrix(aspect);
  shader_->Bind();
  shader_->SetMat4("u_ViewProj", view_proj.Data());
  shader_->SetInt("u_Texture", 0);
  shader_->SetFloat("u_AlphaCutoff", 0.0f);
  shader_->SetInt("u_FogEnabled", fog.enabled ? 1 : 0);
  shader_->SetFloat3("u_FogColor", fog.color.r, fog.color.g, fog.color.b);
  shader_->SetFloat("u_FogStart", fog.start);
  shader_->SetFloat("u_FogEnd", fog.end);

  for (const auto& span : submeshes_) {
    const auto& tex = span.texture ? span.texture : white_texture_;
    if (tex) {
      tex->Bind(0);
    }
    hal::RenderCommand::DrawIndexed(vertex_array_, span.index_count, span.index_offset);
  }

  vertex_array_->Unbind();
  shader_->Unbind();
}

}  // namespace engine::renderer::render25d
