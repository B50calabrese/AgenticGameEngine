#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>

class MenuScene : public engine::core::Scene {
 public:
  MenuScene(engine::core::SceneManager* manager, std::shared_ptr<engine::renderer::Font> font)
      : manager_(manager),
        font_(std::move(font)),
        panel_y_(-200.0f, 180.0f, 1.0f, engine::core::easing::EaseOutBack) {}

  void OnEnter() override {
    panel_y_.Reset();
  }

  void OnUpdate(engine::core::Timestep dt) override {
    panel_y_.Update(dt.GetSeconds());
    if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Space)) {
      manager_->SwitchTo("game");
    }
  }

  void OnRender() override {
    const float y = panel_y_.GetValue();
    engine::renderer::PrimitiveRenderer::DrawQuad(
        280.0f, y, 400.0f, 180.0f, engine::renderer::Color(0.16f, 0.20f, 0.28f, 1.0f));
    if (font_) {
      font_->DrawString("MENU SCENE (EaseOutBack)", {310.0f, y + 110.0f},
                        engine::renderer::Color::White());
      font_->DrawString("Press SPACE for Game Scene", {310.0f, y + 60.0f},
                        engine::renderer::Color::Cyan());
    }
  }

 private:
  engine::core::SceneManager* manager_;
  std::shared_ptr<engine::renderer::Font> font_;
  engine::core::Tween<float> panel_y_;
};

class GameScene : public engine::core::Scene {
 public:
  GameScene(engine::core::SceneManager* manager, std::shared_ptr<engine::renderer::Font> font)
      : manager_(manager),
        font_(std::move(font)),
        circle_x_(160.0f, 800.0f, 2.0f, engine::core::easing::EaseInOutCubic) {}

  void OnEnter() override {
    circle_x_.Reset();
    forward_ = true;
  }

  void OnUpdate(engine::core::Timestep dt) override {
    circle_x_.Update(dt.GetSeconds());
    if (circle_x_.IsFinished()) {
      circle_x_.Reset();
      forward_ = !forward_;
    }
    if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Escape)) {
      manager_->SwitchTo("menu");
    }
  }

  void OnRender() override {
    const float x = forward_ ? circle_x_.GetValue() : (960.0f - circle_x_.GetValue());
    engine::renderer::PrimitiveRenderer::DrawCircle(x, 270.0f, 50.0f,
                                                    engine::renderer::Color::Yellow());
    if (font_) {
      font_->DrawString("GAME SCENE (EaseInOutCubic)", {80.0f, 460.0f},
                        engine::renderer::Color::White());
      font_->DrawString("Press ESC for Menu Scene", {80.0f, 420.0f},
                        engine::renderer::Color::Green());
    }
  }

 private:
  engine::core::SceneManager* manager_;
  std::shared_ptr<engine::renderer::Font> font_;
  engine::core::Tween<float> circle_x_;
  bool forward_ = true;
};

class SceneDemoApp : public engine::core::Application {
 public:
  explicit SceneDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    auto font = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 24);
    scenes_.RegisterScene("menu", std::make_unique<MenuScene>(&scenes_, font));
    scenes_.RegisterScene("game", std::make_unique<GameScene>(&scenes_, font));
    scenes_.SwitchTo("menu");
  }

  void OnUpdate(float dt) override {
    scenes_.Update(engine::core::Timestep(dt));
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    scenes_.Render();
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Scene demo completed." << std::endl;
  }

 private:
  engine::core::SceneManager scenes_;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Scene & Tweening Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  SceneDemoApp app(std::move(config));
  return app.Run();
}
