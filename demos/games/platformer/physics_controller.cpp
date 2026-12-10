#include "physics_controller.h"

#include <cmath>
#include <string>

namespace platformer {

void StepPlatformer(LevelState* state, float dt) {
  if (!state) {
    return;
  }

  using engine::input::Input;
  using engine::input::KeyCode;

  if (Input::IsKeyPressed(KeyCode::R)) {
    ResetLevel(state);
    ENGINE_LOG_INFO("Platformer level reset!");
    return;
  }

  state->elapsed += dt;

  // Update moving platforms
  for (auto& plat : state->platforms) {
    if (plat.is_moving) {
      plat.position.x =
          plat.move_origin_x + std::sin(state->elapsed * plat.move_speed) * plat.move_range;
    }
  }

  constexpr float kMoveSpeed = 280.0f;
  constexpr float kJumpVelocity = 540.0f;
  constexpr float kGravity = -1250.0f;

  Player& player = state->player;
  player.velocity.x = 0.0f;
  if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left)) {
    player.velocity.x -= kMoveSpeed;
  }
  if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) {
    player.velocity.x += kMoveSpeed;
  }

  if (player.is_grounded && (Input::IsKeyPressed(KeyCode::Space) ||
                             Input::IsKeyPressed(KeyCode::W) || Input::IsKeyPressed(KeyCode::Up))) {
    player.velocity.y = kJumpVelocity;
    player.is_grounded = false;
  }

  player.velocity.y += kGravity * dt;

  // Move & resolve X
  player.position.x += player.velocity.x * dt;
  player.position.x = engine::math::Clamp(player.position.x, 0.0f, kScreenWidth - player.size.x);
  for (const auto& plat : state->platforms) {
    if (AabbOverlap(player.position, player.size, plat.position, plat.size)) {
      if (player.velocity.x > 0.0f) {
        player.position.x = plat.position.x - player.size.x;
      } else if (player.velocity.x < 0.0f) {
        player.position.x = plat.position.x + plat.size.x;
      }
    }
  }

  // Move & resolve Y
  player.position.y += player.velocity.y * dt;
  player.is_grounded = false;
  for (const auto& plat : state->platforms) {
    if (AabbOverlap(player.position, player.size, plat.position, plat.size)) {
      if (player.velocity.y < 0.0f) {
        player.position.y = plat.position.y + plat.size.y;
        player.velocity.y = 0.0f;
        player.is_grounded = true;
      } else if (player.velocity.y > 0.0f) {
        player.position.y = plat.position.y - player.size.y;
        player.velocity.y = 0.0f;
      }
    }
  }

  // Pit respawn
  if (player.position.y + player.size.y < -40.0f) {
    ENGINE_LOG_INFO("Fell into pit! Respawning...");
    ResetLevel(state);
    return;
  }

  // Collect coins
  int remaining_coins = 0;
  for (auto& coin : state->coins) {
    if (coin.collected) {
      continue;
    }
    const engine::math::Vector2 coin_pos(coin.position.x - coin.radius,
                                         coin.position.y - coin.radius);
    const engine::math::Vector2 coin_size(coin.radius * 2.0f, coin.radius * 2.0f);
    if (AabbOverlap(player.position, player.size, coin_pos, coin_size)) {
      coin.collected = true;
      state->score += 10;
      ENGINE_LOG_INFO("Coin collected! Score: " + std::to_string(state->score));
    } else {
      ++remaining_coins;
    }
  }

  if (!state->won && remaining_coins == 0) {
    state->won = true;
    ENGINE_LOG_INFO("ALL COINS COLLECTED! You win! (Press R to play again)");
  }
}

}  // namespace platformer
