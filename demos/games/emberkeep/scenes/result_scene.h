#ifndef DEMOS_GAMES_EMBERKEEP_SCENES_RESULT_SCENE_H_
#define DEMOS_GAMES_EMBERKEEP_SCENES_RESULT_SCENE_H_

#include "engine/core/scene.h"

namespace emberkeep {

class EmberkeepApp;

class ResultScene : public engine::core::Scene {
 public:
  explicit ResultScene(EmberkeepApp* app) : app_(app) {}

  void OnEnter() override;
  void OnUpdate(engine::core::Timestep dt) override;
  void OnRender() override;

 private:
  EmberkeepApp* app_ = nullptr;
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_SCENES_RESULT_SCENE_H_
