#include "engine/renderer/draw2d/font.h"

#include <filesystem>

#include <gtest/gtest.h>

namespace engine::renderer::draw2d {
namespace {

TEST(FontTest, MissingFileReturnsNullptr) {
  auto font = Font::Load("nonexistent/path/missing.ttf", 24);
  EXPECT_EQ(font, nullptr);
}

TEST(FontTest, LoadValidFontCreatesAtlasTexture) {
  std::string font_path = "thirdparty/fonts/Quicksand-Regular.ttf";
  if (!std::filesystem::exists(font_path)) {
    font_path = "../../thirdparty/fonts/Quicksand-Regular.ttf";
  }
  auto font = Font::Load(font_path, 32);
  ASSERT_NE(font, nullptr);
  ASSERT_NE(font->GetAtlasTexture(), nullptr);
  EXPECT_EQ(font->GetAtlasTexture()->GetWidth(), 512u);
  EXPECT_EQ(font->GetAtlasTexture()->GetHeight(), 512u);

  EXPECT_FLOAT_EQ(font->MeasureText("").x, 0.0f);
  EXPECT_FLOAT_EQ(font->MeasureText("").y, 0.0f);

  const auto single = font->MeasureText("Hello");
  const auto multi = font->MeasureText("Hello\nWorld!");
  EXPECT_GT(single.x, 20.0f);
  EXPECT_FLOAT_EQ(single.y, 32.0f);
  EXPECT_GT(multi.x, single.x);
  EXPECT_FLOAT_EQ(multi.y, 64.0f);

  const auto wrapped = font->WrapText("one two three four", single.x * 1.1f);
  EXPECT_GE(wrapped.size(), 2u);
  for (const auto& line : wrapped) {
    EXPECT_FALSE(line.empty());
  }
}

}  // namespace
}  // namespace engine::renderer::draw2d
