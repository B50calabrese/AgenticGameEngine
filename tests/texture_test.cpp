#include "engine/renderer/texture.h"

#include "engine/core/asset_manager.h"

#include <cstdint>

#include <gtest/gtest.h>

namespace {

using engine::renderer::Texture2D;
using engine::renderer::TextureFilter;
using engine::renderer::TextureFormat;
using engine::renderer::TextureSpecification;
using engine::renderer::TextureWrap;

TEST(Texture2DTest, SpecificationDefaultsAreValid) {
  TextureSpecification spec;
  EXPECT_EQ(spec.width, 1u);
  EXPECT_EQ(spec.height, 1u);
  EXPECT_EQ(spec.format, TextureFormat::RGBA8);
  EXPECT_TRUE(spec.generate_mips);
  EXPECT_EQ(spec.filter, TextureFilter::kLinear);
  EXPECT_EQ(spec.wrap, TextureWrap::kRepeat);
}

TEST(Texture2DTest, CreateWithNearestClampOptionsPreservesSpecification) {
  TextureSpecification spec;
  spec.width = 16;
  spec.height = 16;
  spec.generate_mips = false;
  spec.filter = TextureFilter::kNearest;
  spec.wrap = TextureWrap::kClampToEdge;

  auto tex = Texture2D::Create(spec);
  ASSERT_NE(tex, nullptr);
  EXPECT_EQ(tex->GetSpecification().filter, TextureFilter::kNearest);
  EXPECT_EQ(tex->GetSpecification().wrap, TextureWrap::kClampToEdge);
  EXPECT_FALSE(tex->GetSpecification().generate_mips);

  engine::core::AssetManager::Clear();
  TextureSpecification nearest_opts;
  nearest_opts.filter = TextureFilter::kNearest;
  nearest_opts.wrap = TextureWrap::kClampToEdge;
  nearest_opts.generate_mips = false;

  auto t_linear = engine::core::AssetManager::GetTexture("missing_sampler_test.png");
  auto t_nearest = engine::core::AssetManager::GetTexture("missing_sampler_test.png", nearest_opts);
  ASSERT_NE(t_linear, nullptr);
  ASSERT_NE(t_nearest, nullptr);
  EXPECT_NE(t_linear.get(), t_nearest.get());
  EXPECT_EQ(engine::core::AssetManager::GetCachedTextureCount(), 2u);
  engine::core::AssetManager::Clear();
}

TEST(Texture2DTest, CreateFromSpecificationInitializesDimensions) {
  TextureSpecification spec;
  spec.width = 64;
  spec.height = 32;
  spec.format = TextureFormat::RGBA8;

  auto texture = Texture2D::Create(spec);
  ASSERT_NE(texture, nullptr);
  EXPECT_EQ(texture->GetWidth(), 64u);
  EXPECT_EQ(texture->GetHeight(), 32u);
  EXPECT_EQ(texture->GetSpecification().format, TextureFormat::RGBA8);

  std::uint32_t white_pixel = 0xFFFFFFFF;
  TextureSpecification tiny_spec;
  tiny_spec.width = 1;
  tiny_spec.height = 1;
  auto tiny_tex = Texture2D::Create(tiny_spec);
  tiny_tex->SetData(&white_pixel, sizeof(white_pixel));
  tiny_tex->Bind(0);
}

TEST(Texture2DTest, MissingFileHandlesGracefully) {
  auto texture = Texture2D::Create("non_existent_texture_file_12345.png");
  ASSERT_NE(texture, nullptr);
  EXPECT_FALSE(texture->IsLoaded());
  EXPECT_EQ(texture->GetWidth(), 0u);
  EXPECT_EQ(texture->GetHeight(), 0u);
}

}  // namespace
