#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>

#include "../common/demo_assets.h"

class SpriteAnimDemoApp : public engine::core::Application {
 public:
  explicit SpriteAnimDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 22);
    sheet_ = engine::renderer::Texture2D::Create("demos/sprite_anim_demo/hero_run.png");
    if (!sheet_ || !sheet_->IsLoaded()) {
      sheet_ = demo_assets::CreateRunningHeroSheet();
    }
  }

  void OnUpdate(float dt) override {
    anim_.Update(dt);
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);

    engine::math::Vector2 uv_min, uv_max;
    anim_.GetFrameUVs(&uv_min, &uv_max);
    const float frame_w = static_cast<float>(sheet_->GetWidth()) / 4.0f;
    const float frame_h = static_cast<float>(sheet_->GetHeight());
    const float draw_h = 160.0f;
    const float draw_w = draw_h * (frame_w / frame_h);
    engine::renderer::PrimitiveRenderer::DrawTexturedQuad({480.0f - draw_w * 0.5f, 200.0f},
                                                          {draw_w, draw_h}, sheet_, uv_min, uv_max,
                                                          0.0f, engine::renderer::Color::White());

    if (font_) {
      font_->DrawString("SpriteAnimation Demo (4-frame procedural sheet)", {210.0f, 420.0f},
                        engine::renderer::Color::White());
      font_->DrawString("Frame: " + std::to_string(anim_.current_frame), {425.0f, 140.0f},
                        engine::renderer::Color::Cyan());
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Sprite animation demo completed." << std::endl;
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_;
  std::shared_ptr<engine::renderer::Texture2D> sheet_;
  engine::renderer::SpriteAnimation anim_{4, 6.0f, 0, 0.0f, true};
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Sprite Animation Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  SpriteAnimDemoApp app(std::move(config));
  return app.Run();
}
