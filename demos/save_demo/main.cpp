#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

class SaveDemoApp : public engine::core::Application {
 public:
  explicit SaveDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 22);
    save_path_ = (std::filesystem::temp_directory_path() / "age_save_demo.sav").string();
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    ui_.BeginFrame(height);

    ui_.Panel({60.0f, 80.0f, 420.0f, 380.0f}, engine::renderer::Color(0.13f, 0.15f, 0.21f, 1.0f),
              engine::renderer::Color(0.35f, 0.40f, 0.52f, 1.0f), 2.0f);

    ui_.Label("Save State Demo", {80.0f, 420.0f}, font_, engine::renderer::Color::White());
    ui_.Label("Gold: " + std::to_string(gold_), {80.0f, 375.0f}, font_,
              engine::renderer::Color::Yellow());
    ui_.Label("Status: " + status_, {80.0f, 340.0f}, font_, engine::renderer::Color::Cyan());

    if (ui_.Button("add_gold", {80.0f, 260.0f, 240.0f, 44.0f}, "Add +50 Gold", font_)) {
      gold_ += 50;
      status_ = "Gold updated";
    }
    if (ui_.Button("save", {80.0f, 200.0f, 240.0f, 44.0f}, "Save State", font_)) {
      engine::serialization::SaveState save;
      save.SetInt("gold", gold_);
      if (save.SaveToFile(save_path_)) {
        status_ = "Saved to " + save_path_;
      }
    }
    if (ui_.Button("load", {80.0f, 140.0f, 240.0f, 44.0f}, "Load State", font_)) {
      engine::serialization::SaveState loaded;
      if (loaded.LoadFromFile(save_path_)) {
        gold_ = loaded.GetInt("gold", gold_);
        status_ = "Loaded from " + save_path_;
      }
    }

    ui_.EndFrame();
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Save demo completed." << std::endl;
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_;
  int gold_ = 100;
  std::string status_ = "Ready";
  std::string save_path_;
  engine::ui::UIContext ui_;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Save State Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  SaveDemoApp app(std::move(config));
  return app.Run();
}
