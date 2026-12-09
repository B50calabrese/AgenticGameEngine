#include "game_app.h"

#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "components.h"
#include "gameplay_systems.h"

namespace action_adventure {

ActionAdventureApp::ActionAdventureApp(engine::core::AppConfig config)
    : engine::core::Application(std::move(config)) {}

void ActionAdventureApp::OnInit() {
  assets_.Load();

  state_.sfx_shoot = engine::audio::AudioEngine::LoadSound("sfx/shoot.wav");
  state_.sfx_hit = engine::audio::AudioEngine::LoadSound("sfx/hit.wav");
  state_.sfx_pickup = engine::audio::AudioEngine::LoadSound("sfx/pickup.wav");

  console_.RegisterCommand("heal", "Restore player HP", [this](const std::vector<std::string>&) {
    if (auto* hp = state_.registry.TryGetComponent<HealthComp>(state_.player)) {
      hp->hp = hp->max_hp;
    }
    return "Player healed!";
  });
  console_.RegisterCommand("god_mode", "Toggle invulnerability",
                           [this](const std::vector<std::string>&) {
                             state_.god_mode = !state_.god_mode;
                             return std::string("God mode: ") + (state_.god_mode ? "ON" : "OFF");
                           });
  console_.RegisterCommand("give_key", "Grant +1 key", [this](const std::vector<std::string>&) {
    ++state_.keys;
    return "Keys: " + std::to_string(state_.keys);
  });

  ResetWorld(&state_);
}

void ActionAdventureApp::OnUpdate(float dt) {
  stats_.Update(dt);
  console_.Update();
  assets_.UpdateAnimations(dt);

  if (state_.on_title) {
    if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Enter) ||
        engine::input::Input::IsKeyPressed(engine::input::KeyCode::Space)) {
      state_.on_title = false;
    }
    return;
  }

  if (state_.game_over || state_.victory) {
    return;
  }

  UpdatePlayerAndCombat(&state_, dt);
  UpdateFireAndProjectiles(&state_, dt);
  UpdateEnemiesAndVictory(&state_, dt);
}

void ActionAdventureApp::OnRender(float, float) {
  if (state_.on_title) {
    RenderTitleScreen(assets_, ui_, &state_);
    return;
  }

  RenderWorld(assets_, state_);
  RenderHud(assets_, state_, console_, stats_);
}

void ActionAdventureApp::OnShutdown() {
  assets_.Release();
  std::cout << "Action Adventure completed." << std::endl;
}

}  // namespace action_adventure
