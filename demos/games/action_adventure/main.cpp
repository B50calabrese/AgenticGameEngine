#include <utility>

#include "components.h"
#include "game_app.h"

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Ruins of Aethel - 5-Room Action Adventure";
  config.width = static_cast<std::uint32_t>(action_adventure::kScreenW);
  config.height = static_cast<std::uint32_t>(action_adventure::kScreenH);
  config.enable_audio = true;
  config.clear_color = engine::renderer::draw2d::Color(0.05f, 0.06f, 0.09f, 1.0f);
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  action_adventure::ActionAdventureApp app(std::move(config));
  return app.Run();
}
