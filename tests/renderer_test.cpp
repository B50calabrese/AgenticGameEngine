#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/draw2d/render_queue.h"
#include "engine/renderer/hal/buffer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/sprite_animation.h"

#include <gtest/gtest.h>

namespace {

using engine::renderer::draw2d::Color;
using engine::renderer::draw2d::PrimitiveRenderer;
using engine::renderer::hal::BufferElement;
using engine::renderer::hal::BufferLayout;
using engine::renderer::hal::ShaderDataType;
using engine::renderer::hal::ShaderDataTypeSize;

TEST(ColorTest, DefaultColorIsOpaqueWhite) {
  Color c;
  EXPECT_FLOAT_EQ(c.r, 1.0f);
  EXPECT_FLOAT_EQ(c.g, 1.0f);
  EXPECT_FLOAT_EQ(c.b, 1.0f);
  EXPECT_FLOAT_EQ(c.a, 1.0f);
}

TEST(ColorTest, FromRgba8ConvertsCorrectly) {
  Color c = Color::FromRgba8(255, 128, 0, 255);
  EXPECT_FLOAT_EQ(c.r, 1.0f);
  EXPECT_NEAR(c.g, 128.0f / 255.0f, 0.001f);
  EXPECT_FLOAT_EQ(c.b, 0.0f);
  EXPECT_FLOAT_EQ(c.a, 1.0f);
}

TEST(ColorTest, FromHexConvertsCorrectly) {
  // 0xFF8000FF -> R=255, G=128, B=0, A=255
  Color c = Color::FromHex(0xFF8000FF);
  EXPECT_FLOAT_EQ(c.r, 1.0f);
  EXPECT_NEAR(c.g, 128.0f / 255.0f, 0.001f);
  EXPECT_FLOAT_EQ(c.b, 0.0f);
  EXPECT_FLOAT_EQ(c.a, 1.0f);
}

TEST(ColorTest, EqualityOperators) {
  Color c1(0.5f, 0.2f, 0.8f, 1.0f);
  Color c2(0.5f, 0.2f, 0.8f, 1.0f);
  Color c3(0.5f, 0.2f, 0.7f, 1.0f);

  EXPECT_EQ(c1, c2);
  EXPECT_NE(c1, c3);
}

TEST(ColorTest, ArithmeticClampsToUnitRange) {
  Color c(0.8f, 0.5f, 0.2f, 1.0f);
  Color added = c + Color(0.5f, 0.7f, 0.9f, 0.0f);
  EXPECT_FLOAT_EQ(added.r, 1.0f);
  EXPECT_FLOAT_EQ(added.g, 1.0f);
  EXPECT_FLOAT_EQ(added.b, 1.0f);

  Color scaled = c * 2.0f;
  EXPECT_FLOAT_EQ(scaled.r, 1.0f);
  EXPECT_FLOAT_EQ(scaled.g, 1.0f);
  EXPECT_FLOAT_EQ(scaled.b, 0.4f);
}

TEST(ColorTest, StandardPresetsAreCorrect) {
  EXPECT_EQ(Color::Red(), Color(1.0f, 0.0f, 0.0f, 1.0f));
  EXPECT_EQ(Color::Green(), Color(0.0f, 1.0f, 0.0f, 1.0f));
  EXPECT_EQ(Color::Blue(), Color(0.0f, 0.0f, 1.0f, 1.0f));
  EXPECT_EQ(Color::Black(), Color(0.0f, 0.0f, 0.0f, 1.0f));
  EXPECT_EQ(Color::Clear(), Color(0.0f, 0.0f, 0.0f, 0.0f));
}

TEST(BufferLayoutTest, ElementSizeAndComponentCount) {
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Float), 4u);
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Float2), 8u);
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Float3), 12u);
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Float4), 16u);
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Mat4), 64u);
  EXPECT_EQ(ShaderDataTypeSize(ShaderDataType::Int), 4u);

  BufferElement elem(ShaderDataType::Float3, "a_Position");
  EXPECT_EQ(elem.GetComponentCount(), 3u);
  EXPECT_EQ(elem.size, 12u);
}

TEST(BufferLayoutTest, LayoutComputesCorrectStrideAndOffsets) {
  BufferLayout layout({
      {ShaderDataType::Float3, "a_Position"},
      {ShaderDataType::Float4, "a_Color"},
      {ShaderDataType::Float2, "a_TexCoord"},
  });

  EXPECT_EQ(layout.GetStride(), 36u);  // 12 + 16 + 8 = 36 bytes

  const auto& elements = layout.GetElements();
  ASSERT_EQ(elements.size(), 3u);

  EXPECT_EQ(elements[0].offset, 0u);
  EXPECT_EQ(elements[0].size, 12u);

  EXPECT_EQ(elements[1].offset, 12u);
  EXPECT_EQ(elements[1].size, 16u);

  EXPECT_EQ(elements[2].offset, 28u);
  EXPECT_EQ(elements[2].size, 8u);
}

TEST(PrimitiveRendererTest, StatisticsResetAndAccumulation) {
  PrimitiveRenderer::ResetStats();
  const auto& stats = PrimitiveRenderer::GetStats();
  EXPECT_EQ(stats.draw_calls, 0u);
  EXPECT_EQ(stats.quad_count, 0u);
  EXPECT_EQ(stats.triangle_count, 0u);
  EXPECT_EQ(stats.line_count, 0u);
}

TEST(RenderQueueTest, SubmitAndClearManagesCommandCount) {
  engine::renderer::draw2d::RenderQueue queue;
  EXPECT_EQ(queue.GetCommandCount(), 0u);

  queue.SubmitQuad(engine::math::Vector2(0.0f, 0.0f), engine::math::Vector2(10.0f, 10.0f),
                   Color::Red(), 1.0f);
  queue.SubmitQuad(engine::math::Vector2(5.0f, 5.0f), engine::math::Vector2(10.0f, 10.0f),
                   Color::Blue(), 0.0f);

  engine::renderer::draw2d::SpriteDrawParams params;
  params.pivot = {0.5f, 0.0f};
  params.flip_x = true;
  params.flip_y = false;
  params.anchor_at_pivot = true;
  queue.SubmitTexturedQuad(engine::math::Vector2(2.0f, 3.0f), engine::math::Vector2(16.0f, 16.0f),
                           nullptr, params, 2.0f);
  EXPECT_EQ(queue.GetCommandCount(), 3u);

  queue.Clear();
  EXPECT_EQ(queue.GetCommandCount(), 0u);
}

TEST(RenderQueueTest, ComputeYSortZAndParallaxPosition) {
  // Lower foot Y (front on screen) produces higher z_index so it draws after higher foot Y.
  const float back_z = engine::renderer::draw2d::RenderQueue::ComputeYSortZ(200.0f, 1.0f);
  const float front_z = engine::renderer::draw2d::RenderQueue::ComputeYSortZ(100.0f, 1.0f);
  EXPECT_GT(front_z, back_z);

  const auto locked_hud = engine::renderer::draw2d::RenderQueue::ComputeParallaxPosition(
      {10.0f, 20.0f}, {300.0f, 40.0f}, {0.0f, 0.0f});
  EXPECT_FLOAT_EQ(locked_hud.x, 310.0f);
  EXPECT_FLOAT_EQ(locked_hud.y, 60.0f);

  const auto half_bg = engine::renderer::draw2d::RenderQueue::ComputeParallaxPosition(
      {10.0f, 20.0f}, {300.0f, 40.0f}, {0.5f, 0.5f});
  EXPECT_FLOAT_EQ(half_bg.x, 160.0f);
  EXPECT_FLOAT_EQ(half_bg.y, 40.0f);

  const auto world_prop = engine::renderer::draw2d::RenderQueue::ComputeParallaxPosition(
      {10.0f, 20.0f}, {300.0f, 40.0f}, {1.0f, 1.0f});
  EXPECT_FLOAT_EQ(world_prop.x, 10.0f);
  EXPECT_FLOAT_EQ(world_prop.y, 20.0f);
}

TEST(RenderCommandStateTest, DefaultsAndScopedDepthCullGuard) {
  using engine::renderer::hal::RenderCommand;
  using engine::renderer::hal::ScopedDepthCullState;

  RenderCommand::SetDepthTest(false);
  RenderCommand::SetDepthMask(true);
  RenderCommand::SetCullFace(false);

  EXPECT_FALSE(RenderCommand::IsDepthTestEnabled());
  EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
  EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());

  {
    ScopedDepthCullState outer(true, false, true);
    EXPECT_TRUE(RenderCommand::IsDepthTestEnabled());
    EXPECT_FALSE(RenderCommand::IsDepthMaskEnabled());
    EXPECT_TRUE(RenderCommand::IsCullFaceEnabled());

    {
      ScopedDepthCullState inner(true, true, false);
      EXPECT_TRUE(RenderCommand::IsDepthTestEnabled());
      EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
      EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());
    }

    EXPECT_TRUE(RenderCommand::IsDepthTestEnabled());
    EXPECT_FALSE(RenderCommand::IsDepthMaskEnabled());
    EXPECT_TRUE(RenderCommand::IsCullFaceEnabled());
  }

  EXPECT_FALSE(RenderCommand::IsDepthTestEnabled());
  EXPECT_TRUE(RenderCommand::IsDepthMaskEnabled());
  EXPECT_FALSE(RenderCommand::IsCullFaceEnabled());
}

TEST(TextureSpecificationTest, WrapAndFilterOptions) {
  using engine::renderer::hal::TextureFilter;
  using engine::renderer::hal::TextureSpecification;
  using engine::renderer::hal::TextureWrap;

  TextureSpecification spec;
  EXPECT_EQ(spec.filter, TextureFilter::kLinear);
  EXPECT_EQ(spec.wrap, TextureWrap::kRepeat);

  spec.filter = TextureFilter::kNearest;
  spec.wrap = TextureWrap::kClampToEdge;
  EXPECT_EQ(spec.filter, TextureFilter::kNearest);
  EXPECT_EQ(spec.wrap, TextureWrap::kClampToEdge);
}

}  // namespace
