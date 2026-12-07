#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <iostream>
#include <memory>
#include <string>

class AudioDemoApp : public engine::core::Application {
 public:
  explicit AudioDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    click_sfx_ = engine::audio::AudioEngine::LoadSound("sfx/click.wav");
    font_ = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 22);
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    ui_.BeginFrame(height);

    ui_.Panel({60.0f, 80.0f, 420.0f, 380.0f}, engine::renderer::Color(0.13f, 0.15f, 0.21f, 1.0f),
              engine::renderer::Color(0.35f, 0.40f, 0.52f, 1.0f), 2.0f);

    ui_.Label("Audio Engine Demo", {80.0f, 420.0f}, font_, engine::renderer::Color::White());
    ui_.Label("SFX Played: " + std::to_string(sfx_count_), {80.0f, 375.0f}, font_,
              engine::renderer::Color::Yellow());
    ui_.Label(std::string("Music: ") +
                  (engine::audio::AudioEngine::IsMusicPlaying() ? "Playing" : "Stopped"),
              {80.0f, 340.0f}, font_, engine::renderer::Color::Cyan());

    if (ui_.Button("sfx", {80.0f, 260.0f, 240.0f, 44.0f}, "Play SFX", font_)) {
      engine::audio::AudioEngine::PlaySfx(click_sfx_);
      ++sfx_count_;
    }
    if (ui_.Button("music", {80.0f, 200.0f, 240.0f, 44.0f}, "Toggle Music", font_)) {
      if (engine::audio::AudioEngine::IsMusicPlaying()) {
        engine::audio::AudioEngine::StopMusic();
      } else {
        engine::audio::AudioEngine::PlayMusic("music/ambient.ogg");
      }
    }
    if (ui_.Button("vol", {80.0f, 140.0f, 240.0f, 44.0f}, "Cycle Volume", font_)) {
      float v = engine::audio::AudioEngine::GetMasterVolume() - 0.25f;
      if (v < 0.0f) {
        v = 1.0f;
      }
      engine::audio::AudioEngine::SetMasterVolume(v);
    }

    ui_.EndFrame();
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Audio demo completed." << std::endl;
  }

 private:
  engine::audio::SoundHandle click_sfx_{};
  std::shared_ptr<engine::renderer::Font> font_;
  int sfx_count_ = 0;
  engine::ui::UIContext ui_;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Audio Demo";
  config.width = 960;
  config.height = 540;
  config.enable_audio = true;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  AudioDemoApp app(std::move(config));
  return app.Run();
}
