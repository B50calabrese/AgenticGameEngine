#include <utility>

#include "game_app.h"
#include "level.h"

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Agentic Game Engine - 2D Platformer";
  config.width = static_cast<std::uint32_t>(platformer::kScreenWidth);
  config.height = static_cast<std::uint32_t>(platformer::kScreenHeight);
  config.clear_color = engine::renderer::draw2d::Color(0.08f, 0.11f, 0.18f, 1.0f);
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  platformer::PlatformerApp app(std::move(config));
  return app.Run();
}
