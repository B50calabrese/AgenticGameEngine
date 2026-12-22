#include "engine/renderer/render25d/billboard_renderer.h"

#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/render25d/shader_25d_internal.h"

#include <algorithm>
#include <utility>

namespace engine::renderer::render25d {

namespace {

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

void ComputeBillboardCorners(const Camera3D& camera, const engine::math::Vector3& world_pos,
                             const engine::math::Vector2& world_size, BillboardMode mode,
                             std::array<engine::math::Vector3, 4>* out_corners) {
  if (out_corners == nullptr) {
    return;
  }

  const float half_w = world_size.x * 0.5f;
  const float half_h = world_size.y * 0.5f;

  engine::math::Vector3 right;
  engine::math::Vector3 up;
  if (mode == BillboardMode::kCylindrical) {
    up = engine::math::Vector3(0.0f, 1.0f, 0.0f);
    const engine::math::Vector3 cam_pos = camera.GetPosition();
    const engine::math::Vector3 to_cam(cam_pos.x - world_pos.x, 0.0f, cam_pos.z - world_pos.z);
    if (to_cam.LengthSquared() > 1e-6f) {
      right = up.Cross(to_cam.Normalized()).Normalized();
    } else {
      right = camera.GetRight();
    }
  } else {
    right = camera.GetRight();
    up = camera.GetUp();
  }

  const engine::math::Vector3 rx = right * half_w;
  const engine::math::Vector3 ry = up * half_h;
  (*out_corners)[0] = world_pos - rx - ry;  // Bottom-left
  (*out_corners)[1] = world_pos + rx - ry;  // Bottom-right
  (*out_corners)[2] = world_pos + rx + ry;  // Top-right
  (*out_corners)[3] = world_pos - rx + ry;  // Top-left
}

BillboardRenderer::~BillboardRenderer() {
  Shutdown();
}

BillboardRenderer::BillboardRenderer(BillboardRenderer&& other) noexcept
    : is_initialized_(other.is_initialized_),
      camera_(other.camera_),
      aspect_(other.aspect_),
      fog_(other.fog_),
      opaque_entries_(std::move(other.opaque_entries_)),
      translucent_entries_(std::move(other.translucent_entries_)),
      batch_vertices_(std::move(other.batch_vertices_)),
      vertex_array_(std::move(other.vertex_array_)),
      vertex_buffer_(std::move(other.vertex_buffer_)),
      index_buffer_(std::move(other.index_buffer_)),
      shader_(std::move(other.shader_)),
      white_texture_(std::move(other.white_texture_)) {
  other.is_initialized_ = false;
  other.opaque_entries_.clear();
  other.translucent_entries_.clear();
  other.batch_vertices_.clear();
}

BillboardRenderer& BillboardRenderer::operator=(BillboardRenderer&& other) noexcept {
  if (this == &other) {
    return *this;
  }
  Shutdown();
  is_initialized_ = other.is_initialized_;
  camera_ = other.camera_;
  aspect_ = other.aspect_;
  fog_ = other.fog_;
  opaque_entries_ = std::move(other.opaque_entries_);
  translucent_entries_ = std::move(other.translucent_entries_);
  batch_vertices_ = std::move(other.batch_vertices_);
  vertex_array_ = std::move(other.vertex_array_);
  vertex_buffer_ = std::move(other.vertex_buffer_);
  index_buffer_ = std::move(other.index_buffer_);
  shader_ = std::move(other.shader_);
  white_texture_ = std::move(other.white_texture_);
  other.is_initialized_ = false;
  other.opaque_entries_.clear();
  other.translucent_entries_.clear();
  other.batch_vertices_.clear();
  return *this;
}

bool BillboardRenderer::Initialize() {
  if (is_initialized_) {
    return true;
  }
  if (!hal::RenderCommand::IsInitialized()) {
    return false;
  }

  vertex_array_ = hal::VertexArray::Create();
  vertex_buffer_ = hal::VertexBuffer::Create(
      static_cast<std::uint32_t>(kMaxQuadsPerBatch * 4 * sizeof(Vertex3D)));
  vertex_buffer_->SetLayout(hal::BufferLayout{
      {hal::ShaderDataType::Float3, "a_Pos"},
      {hal::ShaderDataType::Float2, "a_UV"},
      {hal::ShaderDataType::Float4, "a_Color"},
  });
  vertex_array_->AddVertexBuffer(vertex_buffer_);

  std::vector<std::uint32_t> indices(static_cast<std::size_t>(kMaxQuadsPerBatch) * 6u);
  std::uint32_t offset = 0;
  for (std::size_t i = 0; i < indices.size(); i += 6u) {
    indices[i + 0] = offset + 0;
    indices[i + 1] = offset + 1;
    indices[i + 2] = offset + 2;
    indices[i + 3] = offset + 2;
    indices[i + 4] = offset + 3;
    indices[i + 5] = offset + 0;
    offset += 4;
  }
  index_buffer_ =
      hal::IndexBuffer::Create(indices.data(), static_cast<std::uint32_t>(indices.size()));
  vertex_array_->SetIndexBuffer(index_buffer_);

  shader_ = internal::CreateShader25D();
  white_texture_ = CreateWhiteFallbackTexture();

  opaque_entries_.reserve(128);
  translucent_entries_.reserve(64);
  batch_vertices_.reserve(static_cast<std::size_t>(kMaxQuadsPerBatch) * 4u);

  is_initialized_ = (shader_ != nullptr);
  if (!is_initialized_) {
    Shutdown();
  }
  return is_initialized_;
}

void BillboardRenderer::Shutdown() {
  opaque_entries_.clear();
  translucent_entries_.clear();
  batch_vertices_.clear();
  vertex_array_.reset();
  vertex_buffer_.reset();
  index_buffer_.reset();
  shader_.reset();
  white_texture_.reset();
  is_initialized_ = false;
}

void BillboardRenderer::Begin(const Camera3D& camera, float aspect, const FogConfig& fog) {
  camera_ = camera;
  aspect_ = aspect;
  fog_ = fog;
  opaque_entries_.clear();
  translucent_entries_.clear();
}

void BillboardRenderer::DrawBillboard(const std::shared_ptr<hal::Texture2D>& texture,
                                      const engine::math::Vector3& world_pos,
                                      const engine::math::Vector2& world_size,
                                      const engine::math::Vector4& uv_rect,
                                      const engine::renderer::draw2d::Color& tint,
                                      BillboardMode mode, bool translucent) {
  BillboardEntry entry;
  entry.texture = texture;
  entry.world_pos = world_pos;
  entry.world_size = world_size;
  entry.uv_rect = uv_rect;
  entry.tint = engine::math::Vector4(tint.r, tint.g, tint.b, tint.a);
  entry.mode = mode;
  entry.dist_sq = world_pos.DistanceSquared(camera_.GetPosition());

  if (translucent) {
    translucent_entries_.push_back(std::move(entry));
  } else {
    opaque_entries_.push_back(std::move(entry));
  }
}

void BillboardRenderer::SubmitBatch(const std::shared_ptr<hal::Texture2D>& texture) {
  if (batch_vertices_.empty()) {
    return;
  }
  const std::uint32_t quad_count = static_cast<std::uint32_t>(batch_vertices_.size() / 4u);
  const auto& tex = texture ? texture : white_texture_;
  if (tex) {
    tex->Bind(0);
  }
  vertex_buffer_->SetData(batch_vertices_.data(),
                          static_cast<std::uint32_t>(batch_vertices_.size() * sizeof(Vertex3D)));
  hal::RenderCommand::DrawIndexed(vertex_array_, quad_count * 6u);
  batch_vertices_.clear();
}

void BillboardRenderer::FlushEntrySpan(const std::vector<BillboardEntry>& entries,
                                       bool preserve_order) {
  (void)preserve_order;
  if (entries.empty()) {
    return;
  }

  batch_vertices_.clear();
  std::shared_ptr<hal::Texture2D> current_tex = entries.front().texture;
  std::array<engine::math::Vector3, 4> corners;

  for (const auto& entry : entries) {
    const std::size_t current_quads = batch_vertices_.size() / 4u;
    if (entry.texture.get() != current_tex.get() || current_quads >= kMaxQuadsPerBatch) {
      SubmitBatch(current_tex);
      current_tex = entry.texture;
    }

    ComputeBillboardCorners(camera_, entry.world_pos, entry.world_size, entry.mode, &corners);
    batch_vertices_.push_back(Vertex3D{corners[0], {entry.uv_rect.x, entry.uv_rect.y}, entry.tint});
    batch_vertices_.push_back(Vertex3D{corners[1], {entry.uv_rect.z, entry.uv_rect.y}, entry.tint});
    batch_vertices_.push_back(Vertex3D{corners[2], {entry.uv_rect.z, entry.uv_rect.w}, entry.tint});
    batch_vertices_.push_back(Vertex3D{corners[3], {entry.uv_rect.x, entry.uv_rect.w}, entry.tint});
  }

  SubmitBatch(current_tex);
}

void BillboardRenderer::Flush() {
  if (!is_initialized_ || !hal::RenderCommand::IsInitialized() || !shader_) {
    opaque_entries_.clear();
    translucent_entries_.clear();
    return;
  }
  if (opaque_entries_.empty() && translucent_entries_.empty()) {
    return;
  }

  const auto view_proj = camera_.GetViewProjectionMatrix(aspect_);
  shader_->Bind();
  shader_->SetMat4("u_ViewProj", view_proj.Data());
  shader_->SetInt("u_Texture", 0);
  shader_->SetInt("u_FogEnabled", fog_.enabled ? 1 : 0);
  shader_->SetFloat3("u_FogColor", fog_.color.r, fog_.color.g, fog_.color.b);
  shader_->SetFloat("u_FogStart", fog_.start);
  shader_->SetFloat("u_FogEnd", fog_.end);

  if (!opaque_entries_.empty()) {
    std::sort(opaque_entries_.begin(), opaque_entries_.end(),
              [](const BillboardEntry& a, const BillboardEntry& b) {
                return a.texture.get() < b.texture.get();
              });
    hal::RenderCommand::SetDepthTest(true);
    hal::RenderCommand::SetDepthMask(true);
    hal::RenderCommand::SetCullFace(false);
    hal::RenderCommand::SetBlendMode(hal::BlendMode::kAlpha);
    shader_->SetFloat("u_AlphaCutoff", 0.1f);
    FlushEntrySpan(opaque_entries_, false);
  }

  if (!translucent_entries_.empty()) {
    const engine::math::Vector3 cam_pos = camera_.GetPosition();
    for (auto& entry : translucent_entries_) {
      entry.dist_sq = entry.world_pos.DistanceSquared(cam_pos);
    }
    std::stable_sort(
        translucent_entries_.begin(), translucent_entries_.end(),
        [](const BillboardEntry& a, const BillboardEntry& b) { return a.dist_sq > b.dist_sq; });
    hal::RenderCommand::SetDepthTest(true);
    hal::RenderCommand::SetDepthMask(false);
    hal::RenderCommand::SetCullFace(false);
    hal::RenderCommand::SetBlendMode(hal::BlendMode::kAlpha);
    shader_->SetFloat("u_AlphaCutoff", 0.01f);
    FlushEntrySpan(translucent_entries_, true);
  }

  opaque_entries_.clear();
  translucent_entries_.clear();
}

void BillboardRenderer::End() {
  Flush();
  hal::RenderCommand::SetDepthTest(false);
  hal::RenderCommand::SetDepthMask(true);
  hal::RenderCommand::SetCullFace(false);
  hal::RenderCommand::SetBlendMode(hal::BlendMode::kAlpha);
  if (vertex_array_) {
    vertex_array_->Unbind();
  }
  if (shader_) {
    shader_->Unbind();
  }
}

}  // namespace engine::renderer::render25d
