#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

class DebugDemoApp : public engine::core::Application {
 public:
  explicit DebugDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    console_.SetOpen(true);
    console_.RegisterCommand("add_quad", "Add a quad to the scene",
                             [&](const std::vector<std::string>&) {
                               ++quad_count_;
                               return "Quads: " + std::to_string(quad_count_);
                             });
    console_.Execute("help");
    console_.Execute("add_quad");
  }

  void OnUpdate(float dt) override {
    stats_.Update(dt);
    console_.Update();
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);

    for (int i = 0; i < quad_count_; ++i) {
      engine::renderer::PrimitiveRenderer::DrawQuad(80.0f + static_cast<float>(i * 90), 180.0f,
                                                    64.0f, 64.0f, engine::renderer::Color::Cyan());
    }

    ui_.BeginFrame(height);
    if (ui_.Button("toggle_console", {40.0f, 40.0f, 180.0f, 40.0f}, "Toggle Console", font_)) {
      console_.Toggle();
    }
    if (ui_.Button("toggle_stats", {240.0f, 40.0f, 180.0f, 40.0f}, "Toggle Stats", font_)) {
      stats_.Toggle();
    }
    if (ui_.Button("run_cmd", {440.0f, 40.0f, 180.0f, 40.0f}, "Exec: add_quad", font_)) {
      console_.Execute("add_quad");
    }
    ui_.EndFrame();

    console_.Render(width, height, font_);
    stats_.Render(width, height, font_);

    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Debug demo completed." << std::endl;
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;
  engine::ui::UIContext ui_;
  int quad_count_ = 3;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Debug Console & Stats Overlay Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  DebugDemoApp app(std::move(config));
  return app.Run();
}
