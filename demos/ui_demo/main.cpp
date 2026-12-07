#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>

class UIDemoApp : public engine::core::Application {
 public:
  explicit UIDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 22);
    if (!font_) {
      std::cerr << "Failed to load font." << std::endl;
    }
  }

  void OnRender(float width, float height) override {
    if (!font_) {
      return;
    }

    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    ui_.BeginFrame(height);

    // Left control panel
    ui_.Panel({40.0f, 60.0f, 380.0f, 420.0f}, engine::renderer::Color(0.13f, 0.15f, 0.21f, 1.0f),
              engine::renderer::Color(0.35f, 0.40f, 0.52f, 1.0f), 2.0f);

    ui_.Label("UI & Mouse Hit-Testing", {60.0f, 440.0f}, font_, engine::renderer::Color::White());
    ui_.Label("Clicks: " + std::to_string(click_count_), {60.0f, 390.0f}, font_,
              engine::renderer::Color::Cyan());

    if (ui_.Button("inc", {60.0f, 310.0f, 220.0f, 48.0f}, "Increment (+1)", font_)) {
      ++click_count_;
    }
    if (ui_.Button("reset", {60.0f, 240.0f, 220.0f, 48.0f}, "Reset Counter", font_)) {
      click_count_ = 0;
    }
    if (ui_.Button("color", {60.0f, 170.0f, 220.0f, 48.0f}, "Toggle Card Tint", font_)) {
      accent_alt_ = !accent_alt_;
    }

    // Draggable card on the right
    engine::math::Vector2 drag_delta;
    const bool dragging = ui_.IsDragging("card", card_bounds_, &drag_delta);
    if (dragging) {
      card_bounds_.x += drag_delta.x;
      card_bounds_.y += drag_delta.y;
    }

    const engine::renderer::Color card_bg =
        accent_alt_ ? engine::renderer::Color(0.24f, 0.18f, 0.34f, 1.0f)
                    : engine::renderer::Color(0.16f, 0.26f, 0.24f, 1.0f);
    const engine::renderer::Color card_border =
        dragging ? engine::renderer::Color::Yellow()
                 : (ui_.IsHovered(card_bounds_) ? engine::renderer::Color::Cyan()
                                                : engine::renderer::Color(0.5f, 0.6f, 0.7f, 1.0f));

    ui_.Panel(card_bounds_, card_bg, card_border, 2.5f);
    ui_.Label("Drag Me!", {card_bounds_.x + 38.0f, card_bounds_.y + 110.0f}, font_,
              engine::renderer::Color::White());

    ui_.EndFrame();
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "UI demo completed." << std::endl;
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_;
  engine::ui::UIContext ui_;
  int click_count_ = 0;
  bool accent_alt_ = false;
  engine::ui::Rect card_bounds_{520.0f, 180.0f, 180.0f, 220.0f};
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Interactive UI Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  UIDemoApp app(std::move(config));
  return app.Run();
}
