#include "engine/math/math_utils.h"
#include "engine/math/vector4.h"
#include "engine/platform/window.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/render25d/billboard_renderer.h"
#include "engine/renderer/render25d/camera_3d.h"
#include "engine/renderer/render25d/static_mesh_3d.h"

#include <array>
#include <cmath>
#include <limits>
#include <memory>

#include <gtest/gtest.h>

namespace {

using engine::math::Matrix4;
using engine::math::ToRadians;
using engine::math::Vector2;
using engine::math::Vector3;
using engine::math::Vector4;
using engine::renderer::draw2d::Color;
using engine::renderer::hal::RenderCommand;
using engine::renderer::hal::Texture2D;
using engine::renderer::hal::TextureSpecification;
using engine::renderer::render25d::BillboardMode;
using engine::renderer::render25d::BillboardRenderer;
using engine::renderer::render25d::Camera3D;
using engine::renderer::render25d::ComputeBillboardCorners;
using engine::renderer::render25d::FogConfig;
using engine::renderer::render25d::StaticMesh3D;
using engine::renderer::render25d::Vertex3D;

class StubTexture2D final : public Texture2D {
 public:
  explicit StubTexture2D(std::uint32_t w = 16, std::uint32_t h = 16) {
    spec_.width = w;
    spec_.height = h;
  }

  const TextureSpecification& GetSpecification() const override {
    return spec_;
  }
  std::uint32_t GetWidth() const override {
    return spec_.width;
  }
  std::uint32_t GetHeight() const override {
    return spec_.height;
  }
  std::uint32_t GetRendererId() const override {
    return 0;
  }
  const std::string& GetPath() const override {
    return path_;
  }
  void SetData(const void*, std::uint32_t) override {}
  void Bind(std::uint32_t) const override {}
  bool IsLoaded() const override {
    return true;
  }
  bool operator==(const Texture2D& other) const override {
    return this == &other;
  }

 private:
  TextureSpecification spec_{};
  std::string path_ = "stub.png";
};

void ExpectVec3Near(const Vector3& actual, const Vector3& expected, float tol = 1e-4f) {
  EXPECT_NEAR(actual.x, expected.x, tol);
  EXPECT_NEAR(actual.y, expected.y, tol);
  EXPECT_NEAR(actual.z, expected.z, tol);
}

void ExpectMatrixFinite(const Matrix4& m) {
  for (std::size_t i = 0; i < 16; ++i) {
    EXPECT_TRUE(std::isfinite(m.elements[i])) << "Matrix element " << i << " is non-finite";
  }
}

TEST(Camera3DTest, DefaultOrientationAndBasisVectors) {
  Camera3D camera;
  ExpectVec3Near(camera.GetPosition(), Vector3(0.0f, 0.0f, 0.0f));
  EXPECT_FLOAT_EQ(camera.GetYaw(), 0.0f);
  EXPECT_FLOAT_EQ(camera.GetPitch(), 0.0f);
  ExpectVec3Near(camera.GetForward(), Vector3(0.0f, 0.0f, -1.0f));
  ExpectVec3Near(camera.GetRight(), Vector3(1.0f, 0.0f, 0.0f));
  ExpectVec3Near(camera.GetUp(), Vector3(0.0f, 1.0f, 0.0f));
  ExpectVec3Near(camera.GetFlatForward(), Vector3(0.0f, 0.0f, -1.0f));
}

TEST(Camera3DTest, PitchClampingAndNonFiniteGuards) {
  Camera3D camera(Vector3(1.0f, 2.0f, 3.0f), 0.0f, 10.0f);
  EXPECT_NEAR(camera.GetPitch(), Camera3D::kMaxPitchRadians, 1e-5f);

  camera.SetRotation(0.5f, -10.0f);
  EXPECT_NEAR(camera.GetYaw(), 0.5f, 1e-5f);
  EXPECT_NEAR(camera.GetPitch(), -Camera3D::kMaxPitchRadians, 1e-5f);

  camera.Rotate(0.25f, 5.0f);
  EXPECT_NEAR(camera.GetYaw(), 0.75f, 1e-5f);
  EXPECT_NEAR(camera.GetPitch(), Camera3D::kMaxPitchRadians, 1e-5f);

  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float inf = std::numeric_limits<float>::infinity();
  camera.SetPosition(Vector3(nan, 0.0f, 0.0f));
  ExpectVec3Near(camera.GetPosition(), Vector3(1.0f, 2.0f, 3.0f));

  camera.SetRotation(nan, inf);
  EXPECT_NEAR(camera.GetYaw(), 0.75f, 1e-5f);
  EXPECT_NEAR(camera.GetPitch(), Camera3D::kMaxPitchRadians, 1e-5f);

  camera.Rotate(inf, nan);
  EXPECT_NEAR(camera.GetYaw(), 0.75f, 1e-5f);
  EXPECT_NEAR(camera.GetPitch(), Camera3D::kMaxPitchRadians, 1e-5f);

  camera.SetPerspective(nan, -1.0f, 0.0f);
  EXPECT_GT(camera.GetNearPlane(), 0.0f);
  EXPECT_GT(camera.GetFarPlane(), camera.GetNearPlane());
}

TEST(Camera3DTest, OrthonormalBasisAcrossYawAndPitch) {
  const float yaws[] = {0.0f, ToRadians(35.0f), ToRadians(90.0f), ToRadians(180.0f),
                        ToRadians(-125.0f)};
  const float pitches[] = {ToRadians(-89.0f), ToRadians(-45.0f), 0.0f, ToRadians(45.0f),
                           ToRadians(89.0f)};

  for (float yaw : yaws) {
    for (float pitch : pitches) {
      Camera3D camera(Vector3::Zero(), yaw, pitch);
      const Vector3 forward = camera.GetForward();
      const Vector3 right = camera.GetRight();
      const Vector3 up = camera.GetUp();

      EXPECT_NEAR(forward.Length(), 1.0f, 1e-4f);
      EXPECT_NEAR(right.Length(), 1.0f, 1e-4f);
      EXPECT_NEAR(up.Length(), 1.0f, 1e-4f);

      EXPECT_NEAR(forward.Dot(right), 0.0f, 1e-4f);
      EXPECT_NEAR(forward.Dot(up), 0.0f, 1e-4f);
      EXPECT_NEAR(right.Dot(up), 0.0f, 1e-4f);

      ExpectVec3Near(right.Cross(forward), up, 1e-4f);
    }
  }
}

TEST(Camera3DTest, FlatForwardRemainsHorizontalAtSteepPitch) {
  const float yaw = ToRadians(53.0f);
  const Vector3 expected_flat(std::sin(yaw), 0.0f, -std::cos(yaw));

  Camera3D looking_up(Vector3::Zero(), yaw, Camera3D::kMaxPitchRadians);
  ExpectVec3Near(looking_up.GetFlatForward(), expected_flat, 1e-4f);
  EXPECT_FLOAT_EQ(looking_up.GetFlatForward().y, 0.0f);
  EXPECT_NEAR(looking_up.GetFlatForward().Length(), 1.0f, 1e-4f);

  Camera3D looking_down(Vector3::Zero(), yaw, -Camera3D::kMaxPitchRadians);
  ExpectVec3Near(looking_down.GetFlatForward(), expected_flat, 1e-4f);
  EXPECT_FLOAT_EQ(looking_down.GetFlatForward().y, 0.0f);
  EXPECT_NEAR(looking_down.GetFlatForward().Length(), 1.0f, 1e-4f);
}

TEST(Camera3DTest, ViewAndProjectionMatricesAreFiniteAndValid) {
  Camera3D camera(Vector3(3.0f, 2.0f, 7.0f), ToRadians(25.0f), ToRadians(-15.0f));
  const float aspect = 16.0f / 9.0f;

  const Matrix4 view = camera.GetViewMatrix();
  const Matrix4 proj = camera.GetProjectionMatrix(aspect);
  const Matrix4 vp = camera.GetViewProjectionMatrix(aspect);
  ExpectMatrixFinite(view);
  ExpectMatrixFinite(proj);
  ExpectMatrixFinite(vp);

  // Degenerate aspect ratios fall back cleanly without NaN/Inf.
  ExpectMatrixFinite(camera.GetProjectionMatrix(0.0f));
  ExpectMatrixFinite(camera.GetProjectionMatrix(-1.5f));
  ExpectMatrixFinite(camera.GetProjectionMatrix(std::numeric_limits<float>::quiet_NaN()));

  // A point directly in front of the camera projects near screen center with NDC z in (-1, 1).
  const Vector3 target = camera.GetPosition() + camera.GetForward() * 5.0f;
  const Vector4 clip = vp * Vector4(target.x, target.y, target.z, 1.0f);
  ASSERT_GT(clip.w, 0.0f);
  const Vector3 ndc(clip.x / clip.w, clip.y / clip.w, clip.z / clip.w);
  EXPECT_NEAR(ndc.x, 0.0f, 1e-4f);
  EXPECT_NEAR(ndc.y, 0.0f, 1e-4f);
  EXPECT_GT(ndc.z, -1.0f);
  EXPECT_LT(ndc.z, 1.0f);
}

TEST(StaticMesh3DTest, QuadAndTriangleBatchingAndMoveSemantics) {
  auto tex_a = std::make_shared<StubTexture2D>(16, 16);
  auto tex_b = std::make_shared<StubTexture2D>(16, 16);

  StaticMesh3D mesh;
  mesh.AddQuad(tex_a, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f},
               {0.0f, 1.0f, 0.0f});
  mesh.AddQuad(tex_b, {2.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, {3.0f, 1.0f, 0.0f},
               {2.0f, 1.0f, 0.0f});
  mesh.AddTriangle(tex_a, Vertex3D{{0.0f, 2.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
                   Vertex3D{{1.0f, 2.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
                   Vertex3D{{0.5f, 3.0f, 0.0f}, {0.5f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}});
  mesh.Upload();

  // Interleaved tex_a + tex_b + tex_a batches into exactly 2 submesh spans.
  EXPECT_EQ(mesh.GetSubmeshCount(), 2u);
  EXPECT_EQ(mesh.GetVertexCount(), 11u);  // 4 + 3 (tex_a) + 4 (tex_b)
  EXPECT_EQ(mesh.GetIndexCount(), 15u);   // 6 + 3 (tex_a) + 6 (tex_b)

  const auto& spans = mesh.GetSubmeshes();
  EXPECT_EQ(spans[0].texture, tex_a);
  EXPECT_EQ(spans[0].index_offset, 0u);
  EXPECT_EQ(spans[0].index_count, 9u);
  EXPECT_EQ(spans[1].texture, tex_b);
  EXPECT_EQ(spans[1].index_offset, 9u);
  EXPECT_EQ(spans[1].index_count, 6u);

  // Verify CCW quad indices on first quad: (0,1,2,2,3,0)
  const auto& indices = mesh.GetPackedIndices();
  EXPECT_EQ(indices[0], 0u);
  EXPECT_EQ(indices[1], 1u);
  EXPECT_EQ(indices[2], 2u);
  EXPECT_EQ(indices[3], 2u);
  EXPECT_EQ(indices[4], 3u);
  EXPECT_EQ(indices[5], 0u);

  // Move construction transfers ownership and leaves source empty.
  StaticMesh3D moved(std::move(mesh));
  EXPECT_EQ(mesh.GetSubmeshCount(), 0u);
  EXPECT_EQ(mesh.GetVertexCount(), 0u);
  EXPECT_EQ(moved.GetSubmeshCount(), 2u);
  EXPECT_EQ(moved.GetIndexCount(), 15u);

  // Move assignment transfers and clears source.
  StaticMesh3D assigned;
  assigned = std::move(moved);
  EXPECT_EQ(moved.GetSubmeshCount(), 0u);
  EXPECT_EQ(assigned.GetSubmeshCount(), 2u);

  assigned.Clear();
  EXPECT_EQ(assigned.GetSubmeshCount(), 0u);
  EXPECT_EQ(assigned.GetVertexCount(), 0u);
  EXPECT_EQ(assigned.GetIndexCount(), 0u);
}

TEST(BillboardMathTest, CylindricalRemainsVerticalAcrossPitch) {
  const Vector3 sprite_pos(0.0f, 1.0f, -5.0f);
  const Vector2 sprite_size(2.0f, 3.0f);

  const float pitches[] = {ToRadians(-85.0f), ToRadians(-45.0f), 0.0f, ToRadians(45.0f),
                           ToRadians(85.0f)};
  for (float pitch : pitches) {
    Camera3D cam(Vector3(4.0f, 6.0f, 2.0f), ToRadians(-30.0f), pitch);
    std::array<Vector3, 4> corners;
    ComputeBillboardCorners(cam, sprite_pos, sprite_size, BillboardMode::kCylindrical, &corners);

    // Vertical edges must stay strictly aligned with world +Y.
    EXPECT_NEAR(corners[3].x, corners[0].x, 1e-4f);
    EXPECT_NEAR(corners[3].z, corners[0].z, 1e-4f);
    EXPECT_NEAR(corners[2].x, corners[1].x, 1e-4f);
    EXPECT_NEAR(corners[2].z, corners[1].z, 1e-4f);
    EXPECT_NEAR(corners[3].y - corners[0].y, sprite_size.y, 1e-4f);
    EXPECT_NEAR(corners[2].y - corners[1].y, sprite_size.y, 1e-4f);

    // Bottom/top edges stay horizontal.
    EXPECT_NEAR(corners[0].y, corners[1].y, 1e-4f);
    EXPECT_NEAR(corners[2].y, corners[3].y, 1e-4f);
    EXPECT_NEAR((corners[1] - corners[0]).Length(), sprite_size.x, 1e-4f);
  }

  // Camera directly above sprite falls back cleanly without NaN.
  Camera3D overhead(Vector3(0.0f, 10.0f, -5.0f), 0.0f, -Camera3D::kMaxPitchRadians);
  std::array<Vector3, 4> corners;
  ComputeBillboardCorners(overhead, sprite_pos, sprite_size, BillboardMode::kCylindrical, &corners);
  for (const auto& c : corners) {
    EXPECT_TRUE(std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.z));
  }
}

TEST(BillboardMathTest, SphericalFacesCameraAcrossYawAndPitch) {
  const Vector3 sprite_pos(2.0f, 3.0f, -4.0f);
  const Vector2 sprite_size(1.5f, 2.5f);
  Camera3D cam(Vector3(-1.0f, 5.0f, 2.0f), ToRadians(42.0f), ToRadians(-30.0f));

  std::array<Vector3, 4> corners;
  ComputeBillboardCorners(cam, sprite_pos, sprite_size, BillboardMode::kSpherical, &corners);

  const Vector3 center = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25f;
  ExpectVec3Near(center, sprite_pos, 1e-4f);
  EXPECT_NEAR((corners[1] - corners[0]).Length(), sprite_size.x, 1e-4f);
  EXPECT_NEAR((corners[3] - corners[0]).Length(), sprite_size.y, 1e-4f);

  const Vector3 normal = (corners[1] - corners[0]).Cross(corners[3] - corners[0]).Normalized();
  ExpectVec3Near(normal, -cam.GetForward(), 1e-4f);
}

TEST(BillboardRendererTest, QueueingAndEndRestoresRenderState) {
  auto tex = std::make_shared<StubTexture2D>(8, 8);
  BillboardRenderer renderer;
  Camera3D cam(Vector3(0.0f, 1.5f, 4.0f));

  renderer.Begin(cam, 16.0f / 9.0f);
  renderer.DrawBillboard(tex, {0.0f, 1.0f, 0.0f}, {1.0f, 2.0f});
  renderer.DrawBillboard(tex, {2.0f, 1.0f, -2.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f},
                         Color::White(), BillboardMode::kSpherical, true);
  EXPECT_EQ(renderer.GetQueuedOpaqueCount(), 1u);
  EXPECT_EQ(renderer.GetQueuedTranslucentCount(), 1u);

  // Even without GPU initialization, End() clears queues and enforces 2D-clean state.
  renderer.End();
  EXPECT_EQ(renderer.GetQueuedOpaqueCount(), 0u);
  EXPECT_EQ(renderer.GetQueuedTranslucentCount(), 0u);
  EXPECT_FALSE(RenderCommand::IsDepthTestEnabled());
  EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
  EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());
}

TEST(Z_Render25DGpuTest, StaticMeshAndBillboardRenderAndRestoreState) {
  engine::platform::WindowProps props;
  props.title = "render25d_test";
  props.width = 64;
  props.height = 64;
  props.vsync = false;
  auto window = engine::platform::Window::Create(props);
  if (!window || window->GetNativeWindow() == nullptr) {
    GTEST_SKIP() << "OpenGL window unavailable in this environment";
  }

  ASSERT_TRUE(RenderCommand::Initialize());
  {
    TextureSpecification spec;
    spec.width = 2;
    spec.height = 2;
    spec.generate_mips = false;
    spec.wrap = engine::renderer::hal::TextureWrap::kRepeat;
    spec.filter = engine::renderer::hal::TextureFilter::kNearest;
    auto tex = Texture2D::Create(spec);
    ASSERT_NE(tex, nullptr);
    const std::uint32_t pixels[4] = {0xFFFFFFFFu, 0xFF8888FFu, 0xFF8888FFu, 0xFFFFFFFFu};
    tex->SetData(pixels, sizeof(pixels));

    StaticMesh3D mesh;
    mesh.AddQuad(tex, {-2.0f, 0.0f, -2.0f}, {2.0f, 0.0f, -2.0f}, {2.0f, 0.0f, -6.0f},
                 {-2.0f, 0.0f, -6.0f}, {0.0f, 0.0f}, {4.0f, 4.0f});
    mesh.Upload();
    EXPECT_TRUE(mesh.IsUploaded());

    BillboardRenderer billboards;
    ASSERT_TRUE(billboards.Initialize());

    Camera3D cam(Vector3(0.0f, 2.0f, 2.0f), 0.0f, ToRadians(-15.0f));
    FogConfig fog;
    fog.enabled = true;
    fog.start = 5.0f;
    fog.end = 25.0f;

    RenderCommand::Clear();
    mesh.Draw(cam, 1.0f, fog);
    EXPECT_FALSE(RenderCommand::IsDepthTestEnabled());
    EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
    EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());

    billboards.Begin(cam, 1.0f, fog);
    billboards.DrawBillboard(tex, {0.0f, 1.0f, -4.0f}, {1.0f, 2.0f}, {0.0f, 0.0f, 1.0f, 1.0f},
                             Color::White(), BillboardMode::kCylindrical, false);
    billboards.DrawBillboard(tex, {0.5f, 1.5f, -3.0f}, {0.8f, 0.8f}, {0.0f, 0.0f, 1.0f, 1.0f},
                             Color(1.0f, 0.8f, 0.4f, 0.6f), BillboardMode::kSpherical, true);
    billboards.End();

    EXPECT_FALSE(RenderCommand::IsDepthTestEnabled());
    EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
    EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());
  }
  RenderCommand::Shutdown();
}

}  // namespace
