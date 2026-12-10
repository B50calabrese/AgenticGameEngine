#ifndef DEMOS_GAMES_ACTION_ADVENTURE_GAME_APP_H_
#define DEMOS_GAMES_ACTION_ADVENTURE_GAME_APP_H_

#include "engine/engine.h"

#include "renderer.h"
#include "world_state.h"

namespace action_adventure {

class ActionAdventureApp : public engine::core::Application {
 public:
  explicit ActionAdventureApp(engine::core::AppConfig config);

 protected:
  void OnInit() override;
  void OnUpdate(float dt) override;
  void OnRender(float width, float height) override;
  void OnShutdown() override;

 private:
  WorldState state_;
  GameAssets assets_;
  engine::ui::UIContext ui_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;
};

}  // namespace action_adventure

#endif  // DEMOS_GAMES_ACTION_ADVENTURE_GAME_APP_H_
