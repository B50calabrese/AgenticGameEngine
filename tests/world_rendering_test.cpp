#include "engine/math/matrix4.h"
#include "engine/math/spatial_hash.h"
#include "engine/platform/window.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/draw2d/render_queue.h"
#include "engine/renderer/hal/shader.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/texture_atlas.h"

#include <cmath>
#include <cstdint>
#include <memory>

#include <gtest/gtest.h>

namespace {

class StubTexture2D final : public engine::renderer::hal::Texture2D {
 public:
  StubTexture2D(std::uint32_t w, std::uint32_t h, bool loaded = true) : loaded_(loaded) {
    spec_.width = w;
    spec_.height = h;
  }

  const engine::renderer::hal::TextureSpecification& GetSpecification() const override {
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
    return loaded_;
  }
  bool operator==(const Texture2D& other) const override {
    return this == &other;
  }

 private:
  engine::renderer::hal::TextureSpecification spec_{};
  std::string path_ = "stub.png";
  bool loaded_ = true;
};

TEST(SpatialHashTest, Hash2DDeterminismSeedsAndBounds) {
  const std::uint32_t a1 = engine::math::Hash2D(12, -34, 42u);
  const std::uint32_t a2 = engine::math::Hash2D(12, -34, 42u);
  const std::uint32_t b = engine::math::Hash2D(12, -34, 99u);
  const std::uint32_t c = engine::math::Hash2D(-12, 34, 42u);

  EXPECT_EQ(a1, a2);
  EXPECT_NE(a1, b);
  EXPECT_NE(a1, c);

  for (int y = -8; y <= 8; ++y) {
    for (int x = -8; x <= 8; ++x) {
      const float val = engine::math::Hash2DFloat01(x, y, 7u);
      EXPECT_GE(val, 0.0f);
      EXPECT_LT(val, 1.0f);
    }
  }
}

TEST(SpatialHashTest, ValueNoise2DDeterminismContinuityAndBounds) {
  for (int i = 0; i < 64; ++i) {
    const float fx = -5.3f + static_cast<float>(i) * 0.27f;
    const float fy = 2.1f - static_cast<float>(i) * 0.19f;
    const float n1 = engine::math::ValueNoise2D(fx, fy, 123u);
    const float n2 = engine::math::ValueNoise2D(fx, fy, 123u);
    EXPECT_FLOAT_EQ(n1, n2);
    EXPECT_GE(n1, 0.0f);
    EXPECT_LE(n1, 1.0f);

    const float neighbor = engine::math::ValueNoise2D(fx + 0.005f, fy + 0.005f, 123u);
    EXPECT_LT(std::abs(n1 - neighbor), 0.05f);
  }
}

TEST(TextureAtlasTest, PixelRectConversionWithAndWithoutHalfTexelInset) {
  auto tex = std::make_shared<StubTexture2D>(128, 64);
  engine::renderer::sprites::TextureAtlas atlas(tex);

  EXPECT_EQ(atlas.GetWidth(), 128u);
  EXPECT_EQ(atlas.GetHeight(), 64u);

  // Top-left 32x16 block at (32, 0) in a 128x64 image -> top row in OpenGL V is [0.75, 1.0]
  ASSERT_TRUE(atlas.AddPixelRect("hero_idle", 32.0f, 0.0f, 32.0f, 16.0f, {0.5f, 0.0f}, false));
  const auto* idle = atlas.GetRegion("hero_idle");
  ASSERT_NE(idle, nullptr);
  EXPECT_NEAR(idle->uv_min.x, 32.0f / 128.0f, 1e-5f);
  EXPECT_NEAR(idle->uv_max.x, 64.0f / 128.0f, 1e-5f);
  EXPECT_NEAR(idle->uv_min.y, 1.0f - 16.0f / 64.0f, 1e-5f);
  EXPECT_NEAR(idle->uv_max.y, 1.0f, 1e-5f);
  EXPECT_FLOAT_EQ(idle->pixel_size.x, 32.0f);
  EXPECT_FLOAT_EQ(idle->pixel_size.y, 16.0f);
  EXPECT_FLOAT_EQ(idle->default_pivot.x, 0.5f);
  EXPECT_FLOAT_EQ(idle->default_pivot.y, 0.0f);

  // Half-texel inset enabled by default
  ASSERT_TRUE(atlas.AddPixelRect("hero_inset", 0.0f, 16.0f, 32.0f, 16.0f));
  const auto* inset = atlas.GetRegion("hero_inset");
  ASSERT_NE(inset, nullptr);
  EXPECT_NEAR(inset->uv_min.x, 0.5f / 128.0f, 1e-5f);
  EXPECT_NEAR(inset->uv_max.x, 31.5f / 128.0f, 1e-5f);
  EXPECT_NEAR(inset->uv_min.y, 1.0f - 32.0f / 64.0f + 0.5f / 64.0f, 1e-5f);
  EXPECT_NEAR(inset->uv_max.y, 1.0f - 16.0f / 64.0f - 0.5f / 64.0f, 1e-5f);

  EXPECT_EQ(atlas.GetRegion("missing"), nullptr);
  EXPECT_FALSE(atlas.HasRegion("missing"));
  EXPECT_EQ(atlas.GetRegionCount(), 2u);

  // Invalid rects rejected cleanly
  EXPECT_FALSE(atlas.AddPixelRect("", 0.0f, 0.0f, 16.0f, 16.0f));
  EXPECT_FALSE(atlas.AddPixelRect("bad_size", 0.0f, 0.0f, 0.0f, 16.0f));

  engine::renderer::sprites::TextureAtlas empty_atlas;
  EXPECT_FALSE(empty_atlas.AddPixelRect("no_dims", 0.0f, 0.0f, 16.0f, 16.0f));
}

TEST(PrimitiveRendererWorldTest, ViewportCullingAndBlendModeState) {
  engine::renderer::draw2d::PrimitiveRenderer::Shutdown();
  engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(100.0f, 100.0f);

  engine::renderer::draw2d::PrimitiveRenderer::SetCullBounds({0.0f, 0.0f}, {100.0f, 100.0f});
  EXPECT_TRUE(engine::renderer::draw2d::PrimitiveRenderer::HasCullBounds());

  // Off-screen quads must be culled before packing
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(-50.0f, 10.0f, 20.0f, 20.0f,
                                                        engine::renderer::draw2d::Color::White());
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(120.0f, 120.0f, 10.0f, 10.0f,
                                                        engine::renderer::draw2d::Color::Red());

  auto tex = std::make_shared<StubTexture2D>(32, 32);
  engine::renderer::draw2d::SpriteDrawParams params;
  engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad({150.0f, 50.0f}, {16.0f, 16.0f},
                                                                tex, params);

  // On-screen quads must not be culled
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(10.0f, 10.0f, 20.0f, 20.0f,
                                                        engine::renderer::draw2d::Color::Green());
  engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad({25.0f, 25.0f}, {16.0f, 16.0f}, tex,
                                                                params);

  const auto& stats = engine::renderer::draw2d::PrimitiveRenderer::GetStats();
  EXPECT_EQ(stats.culled_quad_count, 3u);
  EXPECT_EQ(stats.quad_count, 2u);

  // BlendMode tracking and reset on EndBatch
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetBlendMode(),
            engine::renderer::hal::BlendMode::kAlpha);
  engine::renderer::draw2d::PrimitiveRenderer::SetBlendMode(
      engine::renderer::hal::BlendMode::kAdditive);
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetBlendMode(),
            engine::renderer::hal::BlendMode::kAdditive);

  engine::renderer::draw2d::PrimitiveRenderer::ClearCullBounds();
  EXPECT_FALSE(engine::renderer::draw2d::PrimitiveRenderer::HasCullBounds());

  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetBlendMode(),
            engine::renderer::hal::BlendMode::kAlpha);
}

TEST(MaterialWorldTest, AuxTextureSlotAssignmentAndPresetCreation) {
  engine::renderer::draw2d::Material2D mat(nullptr, "WorldMat");
  EXPECT_FALSE(mat.HasAuxTextures());

  auto noise_tex = std::make_shared<StubTexture2D>(64, 64);
  auto shadow_tex = std::make_shared<StubTexture2D>(128, 128);

  mat.SetAuxTexture(0, noise_tex);
  mat.SetAuxTexture(1, shadow_tex);
  mat.SetAuxTexture(5, noise_tex);  // Out of bounds ignored safely

  EXPECT_TRUE(mat.HasAuxTextures());
  EXPECT_EQ(mat.GetAuxTexture(0), noise_tex);
  EXPECT_EQ(mat.GetAuxTexture(1), shadow_tex);
  EXPECT_EQ(mat.GetAuxTexture(2), nullptr);
  EXPECT_EQ(mat.GetAuxTexture(5), nullptr);

  auto mod = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::WorldSpaceModulate);
  ASSERT_NE(mod, nullptr);
  EXPECT_NEAR(mod->GetFloat("u_NoiseScale"), 0.004f, 1e-6f);
  EXPECT_NEAR(mod->GetFloat("u_NoiseStrength"), 0.0f, 1e-6f);
  EXPECT_NEAR(mod->GetFloat("u_ShadowScale"), 0.002f, 1e-6f);
  EXPECT_NEAR(mod->GetFloat("u_ShadowStrength"), 0.0f, 1e-6f);

  auto scroll = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::UVScroll);
  ASSERT_NE(scroll, nullptr);
  EXPECT_NEAR(scroll->GetFloat("u_ShimmerAmount"), 0.0f, 1e-6f);

  auto sway = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::FoliageSway);
  ASSERT_NE(sway, nullptr);
  EXPECT_NEAR(sway->GetFloat("u_SwaySpeed"), 2.5f, 1e-5f);
  EXPECT_NEAR(sway->GetFloat("u_SwayAmount"), 0.02f, 1e-5f);
}

TEST(RenderQueueLayeredTest, SortsByLayerThenZIndexPreservesTieOrderAndResetsState) {
  auto tex = std::make_shared<StubTexture2D>(64, 64);
  engine::renderer::sprites::TextureAtlas atlas(tex);
  ASSERT_TRUE(atlas.AddPixelRect("tile", 0.0f, 0.0f, 32.0f, 32.0f));

  auto mat = std::make_shared<engine::renderer::draw2d::Material2D>(nullptr, "GlowMat");
  engine::renderer::draw2d::RenderQueue queue;

  queue.SubmitQuad({0.0f, 0.0f}, {10.0f, 10.0f}, engine::renderer::draw2d::Color::White(), 5.0f,
                   0.0f, 1, engine::renderer::hal::BlendMode::kAdditive, mat);
  queue.SubmitQuad({1.0f, 0.0f}, {10.0f, 10.0f}, engine::renderer::draw2d::Color::Red(), 10.0f,
                   0.0f, 0, engine::renderer::hal::BlendMode::kAlpha, nullptr);
  queue.SubmitRegion({2.0f, 0.0f}, {16.0f, 16.0f}, atlas, "tile", {}, 1.0f, 1,
                     engine::renderer::hal::BlendMode::kAdditive, mat);
  queue.SubmitQuad({3.0f, 0.0f}, {10.0f, 10.0f}, engine::renderer::draw2d::Color::Blue(), 1.0f,
                   0.0f, 0, engine::renderer::hal::BlendMode::kAlpha, nullptr);
  // Missing region ignored cleanly
  queue.SubmitRegion({0.0f, 0.0f}, {16.0f, 16.0f}, atlas, "missing");

  EXPECT_EQ(queue.GetCommandCount(), 4u);
  queue.Sort();

  const auto& cmds = queue.GetCommands();
  ASSERT_EQ(cmds.size(), 4u);
  // Layer 0 z=1, Layer 0 z=10, Layer 1 z=1, Layer 1 z=5
  EXPECT_EQ(cmds[0].layer, 0u);
  EXPECT_FLOAT_EQ(cmds[0].z_index, 1.0f);
  EXPECT_EQ(cmds[1].layer, 0u);
  EXPECT_FLOAT_EQ(cmds[1].z_index, 10.0f);
  EXPECT_EQ(cmds[2].layer, 1u);
  EXPECT_FLOAT_EQ(cmds[2].z_index, 1.0f);
  EXPECT_EQ(cmds[2].blend_mode, engine::renderer::hal::BlendMode::kAdditive);
  EXPECT_EQ(cmds[2].material, mat);
  EXPECT_EQ(cmds[3].layer, 1u);
  EXPECT_FLOAT_EQ(cmds[3].z_index, 5.0f);

  engine::renderer::draw2d::PrimitiveRenderer::Shutdown();
  queue.Flush(engine::math::Matrix4::Identity());
  EXPECT_EQ(queue.GetCommandCount(), 0u);
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetBlendMode(),
            engine::renderer::hal::BlendMode::kAlpha);
}

TEST(Z_WorldRenderingGpuTest, CompilesNewPresetsAndFlushesLayeredQueueWithAuxTextures) {
  engine::platform::WindowProps props;
  props.title = "world_rendering_test";
  props.width = 64;
  props.height = 64;
  props.vsync = false;
  auto window = engine::platform::Window::Create(props);
  if (!window || window->GetNativeWindow() == nullptr) {
    GTEST_SKIP() << "OpenGL window unavailable in this environment";
  }

  ASSERT_TRUE(engine::renderer::draw2d::PrimitiveRenderer::Initialize());

  auto base_tex =
      engine::renderer::hal::Texture2D::Create(engine::renderer::hal::TextureSpecification{});
  ASSERT_NE(base_tex, nullptr);
  std::uint32_t white = 0xFFFFFFFFu;
  base_tex->SetData(&white, sizeof(white));

  engine::renderer::hal::TextureSpecification aux_spec;
  aux_spec.width = 2;
  aux_spec.height = 2;
  aux_spec.generate_mips = false;
  auto aux_noise = engine::renderer::hal::Texture2D::Create(aux_spec);
  auto aux_shadow = engine::renderer::hal::Texture2D::Create(aux_spec);
  std::uint32_t aux_pixels[4] = {0xFF808080u, 0xFFFFFFFFu, 0xFFC0C0C0u, 0xFF404040u};
  aux_noise->SetData(aux_pixels, sizeof(aux_pixels));
  aux_shadow->SetData(aux_pixels, sizeof(aux_pixels));

  auto mod_mat = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::WorldSpaceModulate);
  auto scroll_mat = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::UVScroll);
  auto sway_mat = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::FoliageSway);
  ASSERT_NE(mod_mat->GetShader(), nullptr);
  ASSERT_NE(scroll_mat->GetShader(), nullptr);
  ASSERT_NE(sway_mat->GetShader(), nullptr);

  mod_mat->SetAuxTexture(0, aux_noise);
  mod_mat->SetAuxTexture(1, aux_shadow);
  mod_mat->SetFloat("u_NoiseStrength", 0.4f);
  mod_mat->SetFloat("u_ShadowStrength", 0.5f);

  engine::renderer::draw2d::RenderQueue queue;
  queue.SubmitTexturedQuad({0.0f, 0.0f}, {32.0f, 32.0f}, base_tex,
                           engine::renderer::draw2d::Color::White(), 0.0f, 0.0f, 0,
                           engine::renderer::hal::BlendMode::kAlpha, mod_mat);
  queue.SubmitTexturedQuad({16.0f, 0.0f}, {32.0f, 32.0f}, base_tex,
                           engine::renderer::draw2d::Color::White(), 0.0f, 0.0f, 1,
                           engine::renderer::hal::BlendMode::kAdditive, scroll_mat);
  queue.SubmitTexturedQuad({32.0f, 0.0f}, {32.0f, 32.0f}, base_tex,
                           engine::renderer::draw2d::Color::White(), 0.0f, 0.0f, 2,
                           engine::renderer::hal::BlendMode::kAlpha, sway_mat);

  engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
  queue.Flush(engine::math::Matrix4::Orthographic(0.0f, 64.0f, 0.0f, 64.0f));
  EXPECT_EQ(queue.GetCommandCount(), 0u);
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetStats().quad_count, 3u);
  EXPECT_GE(engine::renderer::draw2d::PrimitiveRenderer::GetStats().draw_calls, 3u);
  EXPECT_EQ(engine::renderer::draw2d::PrimitiveRenderer::GetBlendMode(),
            engine::renderer::hal::BlendMode::kAlpha);

  engine::renderer::draw2d::PrimitiveRenderer::Shutdown();
}

}  // namespace
