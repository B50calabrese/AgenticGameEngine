#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <iostream>
#include <memory>

namespace {

class HelloAppTutorial : public engine::app::Application {
 public:
  explicit HelloAppTutorial(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot(".");
    hero_tex_ = engine::assets::AssetManager::GetTexture("demos/assets/hero_run.png");
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    hero_anim_.frame_count = 4;
    hero_anim_.fps = 8.0f;

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("move_left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("move_right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("move_up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("move_down", {KeyCode::S, KeyCode::Down});

    std::cout << "Tutorial 01 (Hello App) started. Move with WASD / Arrow keys." << std::endl;
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;
    const float speed = 240.0f;
    float vx = 0.0f;
    float vy = 0.0f;

    if (Input::IsActionPressed("move_left")) {
      vx -= speed;
    }
    if (Input::IsActionPressed("move_right")) {
      vx += speed;
    }
    if (Input::IsActionPressed("move_up")) {
      vy += speed;
    }
    if (Input::IsActionPressed("move_down")) {
      vy -= speed;
    }

    player_pos_.x = std::clamp(player_pos_.x + vx * dt, 32.0f, 880.0f);
    player_pos_.y = std::clamp(player_pos_.y + vy * dt, 32.0f, 460.0f);

    if (vx != 0.0f || vy != 0.0f) {
      hero_anim_.Update(dt);
    } else {
      hero_anim_.Reset();
    }
  }

  void OnRender(float width, float height) override {
    const auto view_proj =
        engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);

    // 1. Submit unordered geometry to RenderQueue; Flush() sorts by Z-index (back-to-front).
    render_queue_.Clear();
    render_queue_.SubmitQuad({420.0f, 180.0f}, {180.0f, 180.0f},
                             engine::renderer::draw2d::Color(0.22f, 0.36f, 0.56f, 1.0f),
                             /*z_index=*/2.0f);
    render_queue_.SubmitQuad({0.0f, 0.0f}, {width, height},
                             engine::renderer::draw2d::Color(0.10f, 0.12f, 0.17f, 1.0f),
                             /*z_index=*/0.0f);
    render_queue_.SubmitQuad({80.0f, 90.0f}, {260.0f, 140.0f},
                             engine::renderer::draw2d::Color(0.18f, 0.24f, 0.34f, 1.0f),
                             /*z_index=*/1.0f);
    render_queue_.SubmitQuad({player_pos_.x + 6.0f, player_pos_.y - 6.0f}, {44.0f, 16.0f},
                             engine::renderer::draw2d::Color(0.03f, 0.04f, 0.06f, 0.6f),
                             /*z_index=*/1.5f);
    render_queue_.Flush(view_proj);

    // 2. Draw animated sprite and HUD overlay in a batched PrimitiveRenderer pass.
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
    if (hero_tex_ && hero_tex_->IsLoaded()) {
      engine::math::Vector2 uv0;
      engine::math::Vector2 uv1;
      hero_anim_.GetFrameUVs(&uv0, &uv1);
      engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(player_pos_, {56.0f, 56.0f},
                                                                    hero_tex_, uv0, uv1);
    } else {
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          player_pos_, {48.0f, 48.0f}, engine::renderer::draw2d::Color::Cyan());
    }

    if (font_ && font_->GetAtlasTexture()) {
      font_->DrawString("Tutorial 01: Application + AssetManager + Input + RenderQueue",
                        {16.0f, height - 30.0f}, engine::renderer::draw2d::Color::White());
      font_->DrawString("WASD / Arrows: Move across Z-layered quads", {16.0f, 18.0f},
                        engine::renderer::draw2d::Color::LightGray());
    }
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    hero_tex_.reset();
    font_.reset();
  }

 private:
  std::shared_ptr<engine::renderer::hal::Texture2D> hero_tex_;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::renderer::sprites::SpriteAnimation hero_anim_;
  engine::renderer::draw2d::RenderQueue render_queue_;
  engine::math::Vector2 player_pos_{220.0f, 220.0f};
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tutorial 01 - Hello App, Assets & RenderQueue";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  HelloAppTutorial app(std::move(config));
  return app.Run();
}
