#include "gameplay_systems.h"

#include <algorithm>
#include <cmath>

#include "components.h"

namespace action_adventure {

void UpdatePlayerAndCombat(WorldState* state, float dt) {
  if (!state || !state->registry.IsAlive(state->player)) {
    return;
  }

  state->shoot_cooldown = std::max(0.0f, state->shoot_cooldown - dt);
  state->slash_timer = std::max(0.0f, state->slash_timer - dt);

  auto& p_tf = state->registry.GetComponent<engine::ecs::Transform2DComponent>(state->player);
  auto& p_hp = state->registry.GetComponent<HealthComp>(state->player);
  p_hp.hit_flash = std::max(0.0f, p_hp.hit_flash - dt);

  float mx = 0.0f;
  float my = 0.0f;
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::W) ||
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::Up)) {
    my += 1.0f;
  }
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::S) ||
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::Down)) {
    my -= 1.0f;
  }
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::A) ||
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::Left)) {
    mx -= 1.0f;
  }
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::D) ||
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::Right)) {
    mx += 1.0f;
  }

  if (mx != 0.0f || my != 0.0f) {
    const float len = std::sqrt(mx * mx + my * my);
    mx /= len;
    my /= len;
    state->facing_x = mx;
    state->facing_y = my;
    p_tf.position.x = std::clamp(p_tf.position.x + mx * 210.0f * dt, 24.0f, kWorldW - 24.0f);
    p_tf.position.y = std::clamp(p_tf.position.y + my * 210.0f * dt, 24.0f, kWorldH - 24.0f);
  }

  // Smooth 4-directional scrolling camera
  const float target_cam_x =
      std::clamp(p_tf.position.x - kScreenW * 0.5f, 0.0f, kWorldW - kScreenW);
  const float target_cam_y =
      std::clamp(p_tf.position.y - kScreenH * 0.5f, 0.0f, kWorldH - kScreenH);
  state->cam_x += (target_cam_x - state->cam_x) * std::min(1.0f, dt * 6.0f);
  state->cam_y += (target_cam_y - state->cam_y) * std::min(1.0f, dt * 6.0f);

  // Shoot arrow (E)
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::E) &&
      state->shoot_cooldown <= 0.0f) {
    state->shoot_cooldown = 0.30f;
    auto arrow = state->registry.CreateEntity();
    state->registry.AddComponent<engine::ecs::Transform2DComponent>(
        arrow, engine::math::Vector2(p_tf.position.x + state->facing_x * 20.0f,
                                     p_tf.position.y + state->facing_y * 20.0f));
    state->registry.AddComponent<VelocityComp>(arrow, state->facing_x * 460.0f,
                                               state->facing_y * 460.0f);
    state->registry.AddComponent<FlammableComp>(arrow, true);
    state->registry.AddComponent<ProjectileComp>(arrow, 1.8f, 25.0f);
    engine::audio::AudioEngine::PlaySfx(state->sfx_shoot);
  }

  // Sword slash (Space)
  if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Space) &&
      state->slash_timer <= 0.0f) {
    state->slash_timer = 0.25f;
    engine::audio::AudioEngine::PlaySfx(state->sfx_shoot);
    const float sx = p_tf.position.x + state->facing_x * 34.0f;
    const float sy = p_tf.position.y + state->facing_y * 34.0f;
    state->registry.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>().Each(
        [&](engine::ecs::EntityId eid, engine::ecs::Transform2DComponent& etf, HealthComp& ehp,
            EnemyComp&) {
          if (CirclesOverlap(sx, sy, 32.0f, etf.position.x, etf.position.y, 20.0f)) {
            ehp.hp -= 30.0f;
            ehp.hit_flash = 0.15f;
            engine::audio::AudioEngine::PlaySfx(state->sfx_hit);
            if (ehp.hp <= 0.0f) {
              state->registry.QueueDestroy(eid);
              state->gems += 10;
            }
          }
        });
  }
}

void UpdateFireAndProjectiles(WorldState* state, float dt) {
  if (!state) {
    return;
  }

  // Move projectiles
  state->registry.GetView<engine::ecs::Transform2DComponent, VelocityComp, ProjectileComp>().Each(
      [&](engine::ecs::EntityId pid, engine::ecs::Transform2DComponent& tf, VelocityComp& vel,
          ProjectileComp& proj) {
        tf.position.x += vel.vx * dt;
        tf.position.y += vel.vy * dt;
        proj.life -= dt;
        if (proj.life <= 0.0f || tf.position.x < 0.0f || tf.position.x > kWorldW) {
          state->registry.QueueDestroy(pid);
        }
      });

  // Emergent ECS fire propagation: FireSource -> Flammable
  state->registry.GetView<engine::ecs::Transform2DComponent, FireSourceComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& ftf,
          const FireSourceComp& src) {
        state->registry.GetView<engine::ecs::Transform2DComponent, FlammableComp>().Each(
            [&](engine::ecs::EntityId tid, const engine::ecs::Transform2DComponent& ttf,
                const FlammableComp&) {
              if (!state->registry.HasComponent<OnFireComp>(tid) &&
                  CirclesOverlap(ftf.position.x, ftf.position.y, src.radius, ttf.position.x,
                                 ttf.position.y, 14.0f)) {
                state->registry.AddComponent<OnFireComp>(tid, 4.5f, 15.0f);
              }
            });
      });

  // Projectile hits (transfers OnFire if arrow is burning)
  state->registry.GetView<engine::ecs::Transform2DComponent, ProjectileComp>().Each(
      [&](engine::ecs::EntityId pid, const engine::ecs::Transform2DComponent& ptf,
          const ProjectileComp& proj) {
        const bool arrow_burning = state->registry.HasComponent<OnFireComp>(pid);
        state->registry.GetView<engine::ecs::Transform2DComponent, HealthComp>().Each(
            [&](engine::ecs::EntityId tid, const engine::ecs::Transform2DComponent& ttf,
                HealthComp& thp) {
              if (tid == state->player || tid == pid) {
                return;
              }
              if (CirclesOverlap(ptf.position.x, ptf.position.y, 10.0f, ttf.position.x,
                                 ttf.position.y, 20.0f)) {
                thp.hp -= proj.damage;
                thp.hit_flash = 0.15f;
                if (arrow_burning && state->registry.HasComponent<FlammableComp>(tid) &&
                    !state->registry.HasComponent<OnFireComp>(tid)) {
                  state->registry.AddComponent<OnFireComp>(tid, 4.0f, 14.0f);
                }
                engine::audio::AudioEngine::PlaySfx(state->sfx_hit);
                state->registry.QueueDestroy(pid);
                if (thp.hp <= 0.0f) {
                  state->registry.QueueDestroy(tid);
                  state->gems += 10;
                }
              }
            });
      });

  // Burn damage-over-time
  state->registry.GetView<OnFireComp, HealthComp>().Each(
      [&](engine::ecs::EntityId eid, OnFireComp& fire, HealthComp& hp) {
        fire.duration -= dt;
        hp.hp -= fire.dps * dt;
        if (hp.hp <= 0.0f) {
          state->registry.QueueDestroy(eid);
          state->gems += 10;
        } else if (fire.duration <= 0.0f) {
          state->registry.RemoveComponent<OnFireComp>(eid);
        }
      });
}

void UpdateEnemiesAndVictory(WorldState* state, float dt) {
  if (!state || !state->registry.IsAlive(state->player)) {
    return;
  }

  const auto& p_tf = state->registry.GetComponent<engine::ecs::Transform2DComponent>(state->player);
  auto& p_hp = state->registry.GetComponent<HealthComp>(state->player);

  state->registry.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>().Each(
      [&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& etf, HealthComp& ehp,
          const EnemyComp& enemy) {
        ehp.hit_flash = std::max(0.0f, ehp.hit_flash - dt);
        const float dx = p_tf.position.x - etf.position.x;
        const float dy = p_tf.position.y - etf.position.y;
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 420.0f && dist > 1.0f) {
          etf.position.x += (dx / dist) * enemy.speed * dt;
          etf.position.y += (dy / dist) * enemy.speed * dt;
        }
        if (!state->god_mode && dist < 26.0f && p_hp.hit_flash <= 0.0f) {
          p_hp.hp -= 15.0f;
          p_hp.hit_flash = 0.5f;
          engine::audio::AudioEngine::PlaySfx(state->sfx_hit);
          if (p_hp.hp <= 0.0f) {
            state->game_over = true;
          }
        }
      });

  if (state->registry.IsAlive(state->relic)) {
    const auto& rtf = state->registry.GetComponent<engine::ecs::Transform2DComponent>(state->relic);
    if (CirclesOverlap(p_tf.position.x, p_tf.position.y, 24.0f, rtf.position.x, rtf.position.y,
                       24.0f)) {
      state->victory = true;
      engine::audio::AudioEngine::PlaySfx(state->sfx_pickup);
    }
  }

  state->registry.FlushDestroyed();
}

}  // namespace action_adventure
