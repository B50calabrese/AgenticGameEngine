#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "asset_browser_model.h"
#include "viewport_math.h"

namespace {

class TempDirGuard {
 public:
  TempDirGuard() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    root_ = std::filesystem::temp_directory_path() / ("age_edit07_test_" + std::to_string(stamp));
    std::filesystem::create_directories(root_);
  }

  ~TempDirGuard() {
    std::error_code ec;
    std::filesystem::remove_all(root_, ec);
  }

  const std::filesystem::path& path() const {
    return root_;
  }

 private:
  std::filesystem::path root_;
};

void TouchFile(const std::filesystem::path& p) {
  std::filesystem::create_directories(p.parent_path());
  std::ofstream out(p);
  out << "test";
}

}  // namespace

TEST(EditorViewportMathTest, ScreenToWorldAndRoundTrip) {
  const editor::ViewportRect vp{100.0f, 50.0f, 800.0f, 600.0f};
  const float cam_x = -200.0f;
  const float cam_y = -150.0f;
  const float cam_zoom = 2.0f;

  // Bottom-left of viewport (mouse_x = 100, mouse_y = 650) maps to (cam_x, cam_y).
  const auto bl_world = editor::ScreenToSceneWorld(vp, 100.0f, 650.0f, cam_x, cam_y, cam_zoom);
  EXPECT_FLOAT_EQ(bl_world.x, -200.0f);
  EXPECT_FLOAT_EQ(bl_world.y, -150.0f);

  // Top-right of viewport (mouse_x = 900, mouse_y = 50) maps to (cam_x + 400, cam_y + 300).
  const auto tr_world = editor::ScreenToSceneWorld(vp, 900.0f, 50.0f, cam_x, cam_y, cam_zoom);
  EXPECT_FLOAT_EQ(tr_world.x, 200.0f);
  EXPECT_FLOAT_EQ(tr_world.y, 150.0f);

  // Arbitrary interior point round-trip.
  const auto world = editor::ScreenToSceneWorld(vp, 350.0f, 250.0f, cam_x, cam_y, cam_zoom);
  const auto back = editor::SceneWorldToScreen(vp, world, cam_x, cam_y, cam_zoom);
  EXPECT_NEAR(back.x, 350.0f, 1e-4f);
  EXPECT_NEAR(back.y, 250.0f, 1e-4f);
}

TEST(EditorViewportMathTest, ClampViewportSizeHandlesEdgeCases) {
  std::uint32_t w = 0;
  std::uint32_t h = 0;

  EXPECT_FALSE(editor::ClampViewportSize(0.0f, 100.0f, &w, &h));
  EXPECT_FALSE(editor::ClampViewportSize(100.0f, 0.0f, &w, &h));
  EXPECT_FALSE(editor::ClampViewportSize(-20.0f, 200.0f, &w, &h));
  EXPECT_FALSE(editor::ClampViewportSize(100.0f, 100.0f, nullptr, &h));
  EXPECT_FALSE(editor::ClampViewportSize(100.0f, 100.0f, &w, nullptr));

  EXPECT_TRUE(editor::ClampViewportSize(640.7f, 360.2f, &w, &h));
  EXPECT_EQ(w, 640u);
  EXPECT_EQ(h, 360u);

  EXPECT_TRUE(editor::ClampViewportSize(12000.0f, 9000.0f, &w, &h));
  EXPECT_EQ(w, 8192u);
  EXPECT_EQ(h, 8192u);
}

TEST(EditorAssetBrowserModelTest, ClassifyAssetExtensionCoversAllKinds) {
  EXPECT_EQ(editor::ClassifyAssetExtension("hero.png"), editor::AssetKind::kTexture);
  EXPECT_EQ(editor::ClassifyAssetExtension("BG.JPG"), editor::AssetKind::kTexture);
  EXPECT_EQ(editor::ClassifyAssetExtension("tile.JPEG"), editor::AssetKind::kTexture);
  EXPECT_EQ(editor::ClassifyAssetExtension("mask.bmp"), editor::AssetKind::kTexture);
  EXPECT_EQ(editor::ClassifyAssetExtension("atlas.TGA"), editor::AssetKind::kTexture);

  EXPECT_EQ(editor::ClassifyAssetExtension("player.lua"), editor::AssetKind::kScript);
  EXPECT_EQ(editor::ClassifyAssetExtension("AI.LUA"), editor::AssetKind::kScript);

  EXPECT_EQ(editor::ClassifyAssetExtension("level1.scene"), editor::AssetKind::kScene);
  EXPECT_EQ(editor::ClassifyAssetExtension("MENU.SCENE"), editor::AssetKind::kScene);

  EXPECT_EQ(editor::ClassifyAssetExtension("jump.wav"), editor::AssetKind::kAudio);
  EXPECT_EQ(editor::ClassifyAssetExtension("bgm.OGG"), editor::AssetKind::kAudio);
  EXPECT_EQ(editor::ClassifyAssetExtension("hit.mp3"), editor::AssetKind::kAudio);
  EXPECT_EQ(editor::ClassifyAssetExtension("theme.flac"), editor::AssetKind::kAudio);

  EXPECT_EQ(editor::ClassifyAssetExtension("ui.ttf"), editor::AssetKind::kFont);
  EXPECT_EQ(editor::ClassifyAssetExtension("UI.OTF"), editor::AssetKind::kFont);

  EXPECT_EQ(editor::ClassifyAssetExtension("readme.md"), editor::AssetKind::kOther);
  EXPECT_EQ(editor::ClassifyAssetExtension("noext"), editor::AssetKind::kOther);
}

TEST(EditorAssetBrowserModelTest, ScanAssetDirectorySortsSkipsHiddenAndFilters) {
  TempDirGuard tmp;
  std::filesystem::create_directories(tmp.path() / "zeta_dir");
  std::filesystem::create_directories(tmp.path() / "Alpha_dir");
  std::filesystem::create_directories(tmp.path() / ".hidden_dir");
  TouchFile(tmp.path() / ".hidden.png");
  TouchFile(tmp.path() / "player.lua");
  TouchFile(tmp.path() / "Hero.png");
  TouchFile(tmp.path() / "level1.scene");

  const auto all = editor::ScanAssetDirectory(tmp.path());
  ASSERT_EQ(all.size(), 5u);
  // Directories first, sorted case-insensitively.
  EXPECT_EQ(all[0].name, "Alpha_dir");
  EXPECT_EQ(all[0].kind, editor::AssetKind::kDirectory);
  EXPECT_EQ(all[1].name, "zeta_dir");
  EXPECT_EQ(all[1].kind, editor::AssetKind::kDirectory);
  // Files next, sorted case-insensitively.
  EXPECT_EQ(all[2].name, "Hero.png");
  EXPECT_EQ(all[2].kind, editor::AssetKind::kTexture);
  EXPECT_EQ(all[3].name, "level1.scene");
  EXPECT_EQ(all[3].kind, editor::AssetKind::kScene);
  EXPECT_EQ(all[4].name, "player.lua");
  EXPECT_EQ(all[4].kind, editor::AssetKind::kScript);

  // Case-insensitive filter.
  const auto filtered = editor::ScanAssetDirectory(tmp.path(), "HERO");
  ASSERT_EQ(filtered.size(), 1u);
  EXPECT_EQ(filtered[0].name, "Hero.png");

  // Non-existent directory returns empty.
  EXPECT_TRUE(editor::ScanAssetDirectory(tmp.path() / "missing").empty());
}

TEST(EditorAssetBrowserModelTest, ResolveParentDirectoryClampsToRoot) {
  const std::filesystem::path root = "/workspace/demos";
  EXPECT_EQ(editor::ResolveParentDirectory(root, root), root);
  EXPECT_EQ(editor::ResolveParentDirectory(root, "/workspace/demos/editor/assets"),
            std::filesystem::path("/workspace/demos/editor"));
  EXPECT_EQ(editor::ResolveParentDirectory(root, "/workspace/demos/editor"), root);
  EXPECT_EQ(editor::ResolveParentDirectory(root, "/workspace"), root);
  EXPECT_EQ(editor::ResolveParentDirectory(root, "/other/place"), root);
}
