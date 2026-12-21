#include "level.h"

namespace platformer {

void ResetLevel(LevelState* state) {
  if (!state) {
    return;
  }

  state->player.position = engine::math::Vector2(60.0f, 80.0f);
  state->player.velocity = engine::math::Vector2::Zero();
  state->player.is_grounded = false;

  state->platforms.clear();
  // Ground segments (with a gap to jump over)
  state->platforms.push_back({engine::math::Vector2(0.0f, 0.0f),
                              engine::math::Vector2(420.0f, 40.0f),
                              engine::renderer::draw2d::Color(0.25f, 0.55f, 0.30f, 1.0f)});
  state->platforms.push_back({engine::math::Vector2(520.0f, 0.0f),
                              engine::math::Vector2(440.0f, 40.0f),
                              engine::renderer::draw2d::Color(0.25f, 0.55f, 0.30f, 1.0f)});

  // Stepping platforms
  state->platforms.push_back({engine::math::Vector2(180.0f, 110.0f),
                              engine::math::Vector2(140.0f, 20.0f),
                              engine::renderer::draw2d::Color(0.35f, 0.45f, 0.65f, 1.0f)});
  state->platforms.push_back({engine::math::Vector2(380.0f, 190.0f),
                              engine::math::Vector2(140.0f, 20.0f),
                              engine::renderer::draw2d::Color(0.35f, 0.45f, 0.65f, 1.0f)});
  state->platforms.push_back({engine::math::Vector2(600.0f, 150.0f),
                              engine::math::Vector2(140.0f, 20.0f),
                              engine::renderer::draw2d::Color(0.35f, 0.45f, 0.65f, 1.0f)});

  // Moving platform
  Platform moving;
  moving.position = engine::math::Vector2(680.0f, 270.0f);
  moving.size = engine::math::Vector2(120.0f, 20.0f);
  moving.color = engine::renderer::draw2d::Color::Orange();
  moving.is_moving = true;
  moving.move_origin_x = 680.0f;
  moving.move_range = 110.0f;
  moving.move_speed = 1.6f;
  state->platforms.push_back(moving);

  // High goal platforms
  state->platforms.push_back({engine::math::Vector2(120.0f, 340.0f),
                              engine::math::Vector2(200.0f, 24.0f),
                              engine::renderer::draw2d::Color(0.55f, 0.35f, 0.75f, 1.0f)});
  state->platforms.push_back({engine::math::Vector2(420.0f, 310.0f),
                              engine::math::Vector2(150.0f, 20.0f),
                              engine::renderer::draw2d::Color(0.35f, 0.45f, 0.65f, 1.0f)});

  state->coins.clear();
  state->coins.push_back({engine::math::Vector2(250.0f, 150.0f)});
  state->coins.push_back({engine::math::Vector2(450.0f, 230.0f)});
  state->coins.push_back({engine::math::Vector2(670.0f, 190.0f)});
  state->coins.push_back({engine::math::Vector2(495.0f, 350.0f)});
  state->coins.push_back({engine::math::Vector2(220.0f, 390.0f)});

  state->score = 0;
  state->won = false;
  state->elapsed = 0.0f;
}

}  // namespace platformer
