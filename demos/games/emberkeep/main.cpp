#include "engine/core/application.h"

#include "emberkeep_app.h"

int main(int argc, char** argv) {
  const int max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  engine::core::AppConfig config;
  config.title = "Emberkeep - Lantern-Lit Action Roguelike Showcase";
  config.width = 1280;
  config.height = 720;
  config.vsync = true;
  config.enable_audio = true;
  config.fixed_dt = 1.0f / 60.0f;
  config.max_frames = max_frames;

  const bool headless_smoke = (max_frames > 0);
  emberkeep::EmberkeepApp app(config, headless_smoke);
  return app.Run();
}
