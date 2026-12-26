#include "engine/core/base.h"
#include "engine/core/log.h"
#include "engine/core/version.h"
#include "engine/engine.h"

#include <gtest/gtest.h>

TEST(CoreTest, VersionMatchesSemanticFormat) {
  auto version = engine::GetVersion();
  EXPECT_EQ(version.major, 0u);
  EXPECT_EQ(version.minor, 2u);
  EXPECT_EQ(version.patch, 0u);

  std::string version_string = engine::GetVersionString();
  EXPECT_EQ(version_string, "0.2.0");
}

TEST(CoreTest, LoggingLevelFilter) {
  engine::core::Log::Initialize();
  engine::core::Log::SetLevel(engine::core::LogLevel::kWarn);
  EXPECT_EQ(engine::core::Log::GetLevel(), engine::core::LogLevel::kWarn);
}

TEST(CoreTest, PlatformDetectionDefined) {
#if defined(ENGINE_PLATFORM_LINUX) || defined(ENGINE_PLATFORM_WINDOWS) || \
    defined(ENGINE_PLATFORM_MACOS)
  SUCCEED();
#else
  FAIL() << "No valid platform detected!";
#endif
}

TEST(CoreTest, VirtualResolutionViewportAndMouseRemapping) {
  using engine::app::Application;
  using engine::app::ScaleMode;

  const auto none_vp = Application::ComputeViewportRect(1280, 720, 320, 180, ScaleMode::kNone);
  EXPECT_EQ(none_vp.x, 0u);
  EXPECT_EQ(none_vp.y, 0u);
  EXPECT_EQ(none_vp.width, 1280u);
  EXPECT_EQ(none_vp.height, 720u);

  // Pillarboxed 16:9 inside wider window
  const auto fit_pillar =
      Application::ComputeViewportRect(1400, 720, 640, 360, ScaleMode::kFitAspect);
  EXPECT_EQ(fit_pillar.width, 1280u);
  EXPECT_EQ(fit_pillar.height, 720u);
  EXPECT_EQ(fit_pillar.x, 60u);
  EXPECT_EQ(fit_pillar.y, 0u);

  // Integer scaling 320x180 inside 1000x600 -> 3x = 960x540
  const auto int_vp =
      Application::ComputeViewportRect(1000, 600, 320, 180, ScaleMode::kIntegerScale);
  EXPECT_EQ(int_vp.width, 960u);
  EXPECT_EQ(int_vp.height, 540u);
  EXPECT_EQ(int_vp.x, 20u);
  EXPECT_EQ(int_vp.y, 30u);

  // Window smaller than virtual resolution falls back to FitAspect cleanly (never 0x0)
  const auto small_int_vp =
      Application::ComputeViewportRect(320, 240, 640, 360, ScaleMode::kIntegerScale);
  EXPECT_EQ(small_int_vp.width, 320u);
  EXPECT_EQ(small_int_vp.height, 180u);
  EXPECT_EQ(small_int_vp.x, 0u);
  EXPECT_EQ(small_int_vp.y, 30u);

  // Remap mouse inside pillarboxed viewport vs inside letterbox bar (clamped and unclamped)
  const auto center = engine::input::Input::RemapMouseToVirtualBottomLeft(
      {500.0f, 300.0f}, 600.0f, 20.0f, 30.0f, 960.0f, 540.0f, 320.0f, 180.0f, true);
  EXPECT_NEAR(center.x, 160.0f, 1e-4f);
  EXPECT_NEAR(center.y, 90.0f, 1e-4f);

  const auto bar_clamped = engine::input::Input::RemapMouseToVirtualBottomLeft(
      {5.0f, 595.0f}, 600.0f, 20.0f, 30.0f, 960.0f, 540.0f, 320.0f, 180.0f, true);
  EXPECT_FLOAT_EQ(bar_clamped.x, 0.0f);
  EXPECT_FLOAT_EQ(bar_clamped.y, 0.0f);

  const auto bar_unclamped = engine::input::Input::RemapMouseToVirtualBottomLeft(
      {5.0f, 595.0f}, 600.0f, 20.0f, 30.0f, 960.0f, 540.0f, 320.0f, 180.0f, false);
  EXPECT_LT(bar_unclamped.x, 0.0f);
  EXPECT_LT(bar_unclamped.y, 0.0f);
}

#if !defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#include "engine/core/application.h"
#include "engine/core/asset_manager.h"
#include "engine/renderer/color.h"
#include "engine/renderer/texture.h"
#include "engine/renderer/tilemap.h"
#include "engine/serialization/scene_serializer.h"

#include <type_traits>

TEST(DeprecatedCompatTest, ForwardingHeadersResolveToCanonicalTypes) {
  static_assert(std::is_same_v<engine::core::Application, engine::app::Application>);
  static_assert(std::is_same_v<engine::core::AssetManager, engine::assets::AssetManager>);
  static_assert(std::is_same_v<engine::renderer::Color, engine::renderer::draw2d::Color>);
  static_assert(std::is_same_v<engine::renderer::Texture2D, engine::renderer::hal::Texture2D>);
  static_assert(std::is_same_v<engine::renderer::Tilemap, engine::renderer::tilemap::Tilemap>);
  static_assert(
      std::is_same_v<engine::serialization::SceneSerializer, engine::ecs::SceneSerializer>);
  SUCCEED();
}
#pragma GCC diagnostic pop
#endif  // !defined(ENGINE_DISABLE_DEPRECATED_SHIMS)
