#ifndef DEMOS_GAMES_ACTION_ADVENTURE_WORLD_STATE_H_
#define DEMOS_GAMES_ACTION_ADVENTURE_WORLD_STATE_H_

#include "engine/engine.h"

namespace action_adventure {

struct WorldState {
  engine::ecs::Registry registry;
  engine::ecs::EntityId player = engine::ecs::kNullEntity;
  engine::ecs::EntityId relic = engine::ecs::kNullEntity;

  engine::audio::SoundHandle sfx_shoot;
  engine::audio::SoundHandle sfx_hit;
  engine::audio::SoundHandle sfx_pickup;

  float cam_x = 0.0f;
  float cam_y = 0.0f;
  float facing_x = 1.0f;
  float facing_y = 0.0f;
  float shoot_cooldown = 0.0f;
  float slash_timer = 0.0f;
  int keys = 0;
  int gems = 0;
  bool god_mode = false;
  bool on_title = true;
  bool game_over = false;
  bool victory = false;
};

void ResetWorld(WorldState* state);

}  // namespace action_adventure

#endif  // DEMOS_GAMES_ACTION_ADVENTURE_WORLD_STATE_H_
