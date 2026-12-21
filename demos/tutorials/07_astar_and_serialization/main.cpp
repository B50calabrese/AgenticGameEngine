#include "engine/engine.h"

#include <filesystem>
#include <string>
#include <vector>

namespace {

class AStarSerializationTutorialApp : public engine::app::Application {
 public:
  explicit AStarSerializationTutorialApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    // 1. Build a standalone Tilemap with a central obstacle wall.
    tilemap_.width = 16;
    tilemap_.height = 9;
    tilemap_.tile_size = 48.0f;
    tilemap_.Resize(16, 9, 0);
    tilemap_.solid_tiles.insert(1);
    for (int y = 2; y <= 6; ++y) {
      tilemap_.SetTile(7, y, 1);
    }

    // 2. Bake AStarGrid2D from solid tiles and compute shortest path.
    engine::renderer::tilemap::BuildAStarGridFromTilemap(tilemap_, &grid_);
    path_ = grid_.FindPath({2, 4}, {13, 4}, false);

    // 3. Demonstrate SaveState + ecs::SceneSerializer round-trip in temp dir.
    const auto temp_dir = std::filesystem::temp_directory_path() / "age_tut07";
    std::filesystem::create_directories(temp_dir);

    engine::ecs::Registry src_reg;
    const auto hero = src_reg.CreateEntity();
    src_reg.AddComponent<engine::ecs::TagComponent>(hero, engine::ecs::TagComponent{"Hero"});
    src_reg.AddComponent<engine::ecs::Transform2DComponent>(
        hero, engine::ecs::Transform2DComponent{{96.0f, 192.0f}});

    const std::string scene_path = (temp_dir / "tut07.scene").string();
    scene_ok_ = engine::ecs::SceneSerializer::Save(scene_path, src_reg) &&
                engine::ecs::SceneSerializer::Load(scene_path, loaded_reg_);

    engine::serialization::SaveState prefs;
    prefs.SetInt("path_length", static_cast<int>(path_.size()));
    const std::string save_path = (temp_dir / "tut07.save").string();
    save_ok_ = prefs.SaveToFile(save_path);

    std::error_code ec;
    std::filesystem::remove_all(temp_dir, ec);
  }

  void OnUpdate(float dt) override {
    if (!path_.empty()) {
      agent_t_ += dt * 3.0f;
      if (agent_t_ >= static_cast<float>(path_.size())) {
        agent_t_ = 0.0f;
      }
    }
  }

  void OnRender(float width, float height) override {
    using engine::renderer::draw2d::Color;
    using engine::renderer::draw2d::PrimitiveRenderer;

    const float ox = 96.0f;
    const float oy = 54.0f;
    const float ts = tilemap_.tile_size;

    PrimitiveRenderer::BeginBatch(width, height, false);
    PrimitiveRenderer::DrawQuad(0.0f, 0.0f, width, height, Color(0.07f, 0.09f, 0.13f, 1.0f));

    for (int y = 0; y < tilemap_.height; ++y) {
      for (int x = 0; x < tilemap_.width; ++x) {
        const bool solid = tilemap_.GetTile(x, y) == 1;
        PrimitiveRenderer::DrawQuad(
            ox + static_cast<float>(x) * ts + 1.0f, oy + static_cast<float>(y) * ts + 1.0f,
            ts - 2.0f, ts - 2.0f,
            solid ? Color(0.55f, 0.25f, 0.25f, 1.0f) : Color(0.14f, 0.18f, 0.26f, 1.0f));
      }
    }

    for (const auto& cell : path_) {
      PrimitiveRenderer::DrawQuad(ox + static_cast<float>(cell.x) * ts + 12.0f,
                                  oy + static_cast<float>(cell.y) * ts + 12.0f, ts - 24.0f,
                                  ts - 24.0f, Color(0.25f, 0.85f, 0.55f, 1.0f));
    }

    if (!path_.empty()) {
      const auto& cur = path_[static_cast<std::size_t>(agent_t_) % path_.size()];
      PrimitiveRenderer::DrawCircle(ox + (static_cast<float>(cur.x) + 0.5f) * ts,
                                    oy + (static_cast<float>(cur.y) + 0.5f) * ts, 14.0f,
                                    Color::Yellow());
    }

    if (font_) {
      const std::string status = "Tutorial 07: A* len=" + std::to_string(path_.size()) +
                                 " | SceneRT=" + (scene_ok_ ? "OK" : "FAIL") +
                                 " | SaveState=" + (save_ok_ ? "OK" : "FAIL");
      font_->DrawString(status, {24.0f, height - 32.0f}, Color::White());
    }
    PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    font_.reset();
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::renderer::tilemap::Tilemap tilemap_;
  engine::math::AStarGrid2D grid_;
  std::vector<engine::math::GridCoord> path_;
  engine::ecs::Registry loaded_reg_;
  float agent_t_ = 0.0f;
  bool scene_ok_ = false;
  bool save_ok_ = false;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "Tutorial 07 - AStarGrid2D & SceneSerializer";
  cfg.width = 960;
  cfg.height = 540;
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  AStarSerializationTutorialApp app(std::move(cfg));
  return app.Run();
}
