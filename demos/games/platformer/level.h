#ifndef DEMOS_GAMES_PLATFORMER_LEVEL_H_
#define DEMOS_GAMES_PLATFORMER_LEVEL_H_

#include "engine/engine.h"

#include <vector>

namespace platformer {

inline constexpr float kScreenWidth = 960.0f;
inline constexpr float kScreenHeight = 540.0f;

struct Platform {
  engine::math::Vector2 position;
  engine::math::Vector2 size;
  engine::renderer::draw2d::Color color;
  bool is_moving = false;
  float move_origin_x = 0.0f;
  float move_range = 0.0f;
  float move_speed = 0.0f;
};

struct Coin {
  engine::math::Vector2 position;
  float radius = 10.0f;
  bool collected = false;
};

struct Player {
  engine::math::Vector2 position;
  engine::math::Vector2 velocity;
  engine::math::Vector2 size{28.0f, 40.0f};
  bool is_grounded = false;
};

struct LevelState {
  Player player;
  std::vector<Platform> platforms;
  std::vector<Coin> coins;
  int score = 0;
  bool won = false;
  float elapsed = 0.0f;
};

inline bool AabbOverlap(const engine::math::Vector2& a_pos, const engine::math::Vector2& a_size,
                        const engine::math::Vector2& b_pos, const engine::math::Vector2& b_size) {
  return (a_pos.x < b_pos.x + b_size.x) && (a_pos.x + a_size.x > b_pos.x) &&
         (a_pos.y < b_pos.y + b_size.y) && (a_pos.y + a_size.y > b_pos.y);
}

void ResetLevel(LevelState* state);

}  // namespace platformer

#endif  // DEMOS_GAMES_PLATFORMER_LEVEL_H_
