#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>

class FontApp : public engine::core::Application {
 public:
  explicit FontApp(engine::core::AppConfig config) : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    const std::string font_path = "thirdparty/fonts/Quicksand-Regular.ttf";
    font_large_ = engine::renderer::Font::Load(font_path, 48);
    font_small_ = engine::renderer::Font::Load(font_path, 24);
    if (!font_large_ || !font_small_) {
      std::cerr << "Failed to load font: " << font_path << std::endl;
      return;
    }

    std::cout << "Loaded font from " << font_path << " (atlas size "
              << font_large_->GetAtlasTexture()->GetWidth() << "x"
              << font_large_->GetAtlasTexture()->GetHeight() << ")" << std::endl;
  }

  void OnRender(float width, float height) override {
    if (!font_large_ || !font_small_) {
      return;
    }

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);

    font_large_->DrawString("Agentic Game Engine", {80.0f, 400.0f},
                            engine::renderer::Color::White());
    font_small_->DrawString("TrueType Font & Glyph Atlas Rendering (REND-04)", {80.0f, 340.0f},
                            engine::renderer::Color::Cyan());
    font_small_->DrawString("ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 !@#$%", {80.0f, 260.0f},
                            engine::renderer::Color::Yellow());
    font_small_->DrawString("Rotated Text!", {600.0f, 160.0f}, engine::renderer::Color::Green(),
                            0.25f);

    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Font demo completed." << std::endl;
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_large_;
  std::shared_ptr<engine::renderer::Font> font_small_;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Font & Text Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  FontApp app(std::move(config));
  return app.Run();
}
