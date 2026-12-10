#ifndef DEMOS_GAMES_PLATFORMER_GAME_APP_H_
#define DEMOS_GAMES_PLATFORMER_GAME_APP_H_

#include "engine/engine.h"

#include "level.h"

namespace platformer {

class PlatformerApp : public engine::core::Application {
 public:
  explicit PlatformerApp(engine::core::AppConfig config);

 protected:
  void OnInit() override;
  void OnUpdate(float dt) override;
  void OnRender(float width, float height) override;
  void OnShutdown() override;

 private:
  LevelState state_;
};

}  // namespace platformer

#endif  // DEMOS_GAMES_PLATFORMER_GAME_APP_H_
