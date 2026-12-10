#include "world_state.h"

#include "components.h"

namespace action_adventure {

void ResetWorld(WorldState* state) {
  if (!state) {
    return;
  }

  state->registry = engine::ecs::Registry();
  state->keys = 0;
  state->gems = 0;
  state->cam_x = kScreenW;
  state->cam_y = kScreenH;
  state->facing_x = 1.0f;
  state->facing_y = 0.0f;
  state->shoot_cooldown = 0.0f;
  state->slash_timer = 0.0f;
  state->game_over = false;
  state->victory = false;

  state->player = state->registry.CreateEntity();
  state->registry.AddComponent<engine::ecs::TagComponent>(state->player, "Player");
  state->registry.AddComponent<engine::ecs::Transform2DComponent>(
      state->player, engine::math::Vector2(kScreenW + 480.0f, kScreenH + 270.0f));
  state->registry.AddComponent<HealthComp>(state->player, 100.0f, 100.0f, 0.0f);

  // 5 rooms in a 4-directional cross: Center(1,1), North(1,2), South(1,0), West(0,1), East(2,1)
  constexpr int kRoomCoords[5][2] = {{1, 1}, {1, 2}, {1, 0}, {0, 1}, {2, 1}};
  for (int r = 0; r < 5; ++r) {
    const float rx = static_cast<float>(kRoomCoords[r][0]) * kScreenW;
    const float ry = static_cast<float>(kRoomCoords[r][1]) * kScreenH;

    auto brazier = state->registry.CreateEntity();
    state->registry.AddComponent<engine::ecs::Transform2DComponent>(
        brazier, engine::math::Vector2(rx + 360.0f, ry + 270.0f));
    state->registry.AddComponent<FireSourceComp>(brazier, 40.0f);

    auto crate = state->registry.CreateEntity();
    state->registry.AddComponent<engine::ecs::Transform2DComponent>(
        crate, engine::math::Vector2(rx + 540.0f, ry + 160.0f));
    state->registry.AddComponent<FlammableComp>(crate, true);
    state->registry.AddComponent<HealthComp>(crate, 30.0f, 30.0f, 0.0f);
    state->registry.AddComponent<CrateComp>(crate);

    const int enemy_count = 2 + r;
    for (int i = 0; i < enemy_count; ++i) {
      auto enemy = state->registry.CreateEntity();
      state->registry.AddComponent<engine::ecs::Transform2DComponent>(
          enemy, engine::math::Vector2(rx + 220.0f + static_cast<float>((i * 140) % 520),
                                       ry + 120.0f + static_cast<float>((i * 110) % 300)));
      state->registry.AddComponent<HealthComp>(enemy, 45.0f + r * 10.0f, 45.0f + r * 10.0f, 0.0f);
      state->registry.AddComponent<FlammableComp>(enemy, true);
      state->registry.AddComponent<EnemyComp>(enemy, 65.0f + r * 8.0f, r);
    }
  }

  // Relic in East Sanctum (2, 1)
  state->relic = state->registry.CreateEntity();
  state->registry.AddComponent<engine::ecs::Transform2DComponent>(
      state->relic, engine::math::Vector2(2.0f * kScreenW + 760.0f, kScreenH + 270.0f));
  state->registry.AddComponent<PickupComp>(state->relic, true, 100);
}

}  // namespace action_adventure
