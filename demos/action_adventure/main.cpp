#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

constexpr float kScreenW = 960.0f;
constexpr float kScreenH = 540.0f;
constexpr int kNumRooms = 5;
constexpr float kWorldW = kScreenW * kNumRooms;

struct VelocityComp {
  float vx = 0.0f;
  float vy = 0.0f;
};

struct HealthComp {
  float hp = 100.0f;
  float max_hp = 100.0f;
  float hit_flash = 0.0f;
};

struct FireSourceComp {
  float radius = 36.0f;
};

struct FlammableComp {
  bool ignitable = true;
};

struct OnFireComp {
  float duration = 4.0f;
  float dps = 12.0f;
};

struct ProjectileComp {
  float life = 2.0f;
  float damage = 20.0f;
};

struct EnemyComp {
  float speed = 75.0f;
  int room_index = 0;
};

struct PickupComp {
  bool is_key = false;
  int value = 10;
};

struct CrateComp {};

bool CirclesOverlap(float x1, float y1, float r1, float x2, float y2, float r2) {
  const float dx = x1 - x2;
  const float dy = y1 - y2;
  const float r = r1 + r2;
  return (dx * dx + dy * dy) <= (r * r);
}

class ActionAdventureGame {
 public:
  ActionAdventureGame(std::shared_ptr<engine::renderer::Font> font)
      : font_(std::move(font)) {
    sfx_shoot_ = engine::audio::AudioEngine::LoadSound("sfx/shoot.wav");
    sfx_hit_ = engine::audio::AudioEngine::LoadSound("sfx/hit.wav");
    sfx_pickup_ = engine::audio::AudioEngine::LoadSound("sfx/pickup.wav");

    console_.RegisterCommand("heal", "Restore player HP",
                             [this](const std::vector<std::string>&) {
                               if (auto* hp = registry_.TryGetComponent<HealthComp>(player_)) {
                                 hp->hp = hp->max_hp;
                               }
                               return "Player healed!";
                             });
    console_.RegisterCommand("god_mode", "Toggle invulnerability",
                             [this](const std::vector<std::string>&) {
                               god_mode_ = !god_mode_;
                               return std::string("God mode: ") +
                                      (god_mode_ ? "ON" : "OFF");
                             });
    console_.RegisterCommand("give_key", "Grant +1 key",
                             [this](const std::vector<std::string>&) {
                               ++keys_;
                               return "Keys: " + std::to_string(keys_);
                             });

    ResetWorld();
  }

  void ResetWorld() {
    registry_ = engine::ecs::Registry();
    keys_ = 0;
    gems_ = 0;
    cam_x_ = 0.0f;
    game_over_ = false;
    victory_ = false;

    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Player");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(120.0f, 270.0f));
    registry_.AddComponent<HealthComp>(player_, 100.0f, 100.0f, 0.0f);

    // Populate 5 rooms with braziers (FireSource), crates, and enemies
    for (int r = 0; r < kNumRooms; ++r) {
      const float rx = static_cast<float>(r) * kScreenW;

      // Lit brazier in each room
      auto brazier = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          brazier, engine::math::Vector2(rx + 360.0f, 270.0f));
      registry_.AddComponent<FireSourceComp>(brazier, 40.0f);

      // Flammable wooden crate
      auto crate = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          crate, engine::math::Vector2(rx + 540.0f, 160.0f));
      registry_.AddComponent<FlammableComp>(crate, true);
      registry_.AddComponent<HealthComp>(crate, 30.0f, 30.0f, 0.0f);
      registry_.AddComponent<CrateComp>(crate);

      // Enemies per room (scales with room index)
      const int enemy_count = 2 + r;
      for (int i = 0; i < enemy_count; ++i) {
        auto enemy = registry_.CreateEntity();
        registry_.AddComponent<engine::ecs::Transform2DComponent>(
            enemy,
            engine::math::Vector2(rx + 560.0f + static_cast<float>(i * 75),
                                  120.0f + static_cast<float>((i * 110) % 320)));
        registry_.AddComponent<HealthComp>(enemy, 45.0f + r * 10.0f,
                                           45.0f + r * 10.0f, 0.0f);
        registry_.AddComponent<FlammableComp>(enemy, true);
        registry_.AddComponent<EnemyComp>(enemy, 65.0f + r * 8.0f, r);
      }
    }

    // Relic in Room 5
    relic_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        relic_, engine::math::Vector2(kWorldW - 120.0f, 270.0f));
    registry_.AddComponent<PickupComp>(relic_, true, 100);
  }

  void Update(float dt) {
    stats_.Update(dt);
    console_.Update();
    if (game_over_ || victory_) {
      return;
    }

    shoot_cooldown_ = std::max(0.0f, shoot_cooldown_ - dt);
    slash_timer_ = std::max(0.0f, slash_timer_ - dt);

    auto& p_tf =
        registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    auto& p_hp = registry_.GetComponent<HealthComp>(player_);
    p_hp.hit_flash = std::max(0.0f, p_hp.hit_flash - dt);

    // Player movement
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
      facing_x_ = mx;
      facing_y_ = my;
      p_tf.position.x = std::clamp(p_tf.position.x + mx * 210.0f * dt, 24.0f,
                                   kWorldW - 24.0f);
      p_tf.position.y = std::clamp(p_tf.position.y + my * 210.0f * dt, 24.0f,
                                   kScreenH - 24.0f);
    }

    // Smooth scrolling camera
    const float target_cam_x =
        std::clamp(p_tf.position.x - kScreenW * 0.4f, 0.0f, kWorldW - kScreenW);
    cam_x_ += (target_cam_x - cam_x_) * std::min(1.0f, dt * 6.0f);

    // Shoot arrow (E)
    if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::E) &&
        shoot_cooldown_ <= 0.0f) {
      shoot_cooldown_ = 0.30f;
      auto arrow = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          arrow, engine::math::Vector2(p_tf.position.x + facing_x_ * 20.0f,
                                       p_tf.position.y + facing_y_ * 20.0f));
      registry_.AddComponent<VelocityComp>(arrow, facing_x_ * 460.0f,
                                           facing_y_ * 460.0f);
      registry_.AddComponent<FlammableComp>(arrow, true);
      registry_.AddComponent<ProjectileComp>(arrow, 1.8f, 25.0f);
      engine::audio::AudioEngine::PlaySfx(sfx_shoot_);
    }

    // Sword slash (Space)
    if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Space) &&
        slash_timer_ <= 0.0f) {
      slash_timer_ = 0.25f;
      engine::audio::AudioEngine::PlaySfx(sfx_shoot_);
      const float sx = p_tf.position.x + facing_x_ * 34.0f;
      const float sy = p_tf.position.y + facing_y_ * 34.0f;
      registry_.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>()
          .Each([&](engine::ecs::EntityId eid,
                    engine::ecs::Transform2DComponent& etf, HealthComp& ehp,
                    EnemyComp&) {
            if (CirclesOverlap(sx, sy, 32.0f, etf.position.x, etf.position.y,
                               20.0f)) {
              ehp.hp -= 30.0f;
              ehp.hit_flash = 0.15f;
              engine::audio::AudioEngine::PlaySfx(sfx_hit_);
              if (ehp.hp <= 0.0f) {
                registry_.QueueDestroy(eid);
                gems_ += 10;
              }
            }
          });
    }

    // Move projectiles
    registry_.GetView<engine::ecs::Transform2DComponent, VelocityComp, ProjectileComp>()
        .Each([&](engine::ecs::EntityId pid,
                  engine::ecs::Transform2DComponent& tf, VelocityComp& vel,
                  ProjectileComp& proj) {
          tf.position.x += vel.vx * dt;
          tf.position.y += vel.vy * dt;
          proj.life -= dt;
          if (proj.life <= 0.0f || tf.position.x < 0.0f ||
              tf.position.x > kWorldW) {
            registry_.QueueDestroy(pid);
          }
        });

    // Emergent ECS Fire Propagation: FireSource -> Flammable
    registry_.GetView<engine::ecs::Transform2DComponent, FireSourceComp>().Each(
        [&](engine::ecs::EntityId,
            const engine::ecs::Transform2DComponent& ftf,
            const FireSourceComp& src) {
          registry_.GetView<engine::ecs::Transform2DComponent, FlammableComp>()
              .Each([&](engine::ecs::EntityId tid,
                        const engine::ecs::Transform2DComponent& ttf,
                        const FlammableComp&) {
                if (!registry_.HasComponent<OnFireComp>(tid) &&
                    CirclesOverlap(ftf.position.x, ftf.position.y, src.radius,
                                   ttf.position.x, ttf.position.y, 14.0f)) {
                  registry_.AddComponent<OnFireComp>(tid, 4.5f, 15.0f);
                }
              });
        });

    // Projectile hits (transfers OnFire if arrow is burning!)
    registry_.GetView<engine::ecs::Transform2DComponent, ProjectileComp>().Each(
        [&](engine::ecs::EntityId pid,
            const engine::ecs::Transform2DComponent& ptf,
            const ProjectileComp& proj) {
          const bool arrow_burning = registry_.HasComponent<OnFireComp>(pid);
          registry_.GetView<engine::ecs::Transform2DComponent, HealthComp>()
              .Each([&](engine::ecs::EntityId tid,
                        const engine::ecs::Transform2DComponent& ttf,
                        HealthComp& thp) {
                if (tid == player_ || tid == pid) {
                  return;
                }
                if (CirclesOverlap(ptf.position.x, ptf.position.y, 10.0f,
                                   ttf.position.x, ttf.position.y, 20.0f)) {
                  thp.hp -= proj.damage;
                  thp.hit_flash = 0.15f;
                  if (arrow_burning &&
                      registry_.HasComponent<FlammableComp>(tid) &&
                      !registry_.HasComponent<OnFireComp>(tid)) {
                    registry_.AddComponent<OnFireComp>(tid, 4.0f, 14.0f);
                  }
                  engine::audio::AudioEngine::PlaySfx(sfx_hit_);
                  registry_.QueueDestroy(pid);
                  if (thp.hp <= 0.0f) {
                    registry_.QueueDestroy(tid);
                    gems_ += 10;
                  }
                }
              });
        });

    // Burn damage-over-time
    registry_.GetView<OnFireComp, HealthComp>().Each(
        [&](engine::ecs::EntityId eid, OnFireComp& fire, HealthComp& hp) {
          fire.duration -= dt;
          hp.hp -= fire.dps * dt;
          if (hp.hp <= 0.0f) {
            registry_.QueueDestroy(eid);
            gems_ += 10;
          } else if (fire.duration <= 0.0f) {
            registry_.RemoveComponent<OnFireComp>(eid);
          }
        });

    // Enemy AI chase within active room
    registry_.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>()
        .Each([&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& etf,
                  HealthComp& ehp, const EnemyComp& enemy) {
          ehp.hit_flash = std::max(0.0f, ehp.hit_flash - dt);
          const float dx = p_tf.position.x - etf.position.x;
          const float dy = p_tf.position.y - etf.position.y;
          const float dist = std::sqrt(dx * dx + dy * dy);
          if (dist < 420.0f && dist > 1.0f) {
            etf.position.x += (dx / dist) * enemy.speed * dt;
            etf.position.y += (dy / dist) * enemy.speed * dt;
          }
          if (!god_mode_ && dist < 26.0f && p_hp.hit_flash <= 0.0f) {
            p_hp.hp -= 15.0f;
            p_hp.hit_flash = 0.5f;
            engine::audio::AudioEngine::PlaySfx(sfx_hit_);
            if (p_hp.hp <= 0.0f) {
              game_over_ = true;
            }
          }
        });

    // Relic pickup
    if (registry_.IsAlive(relic_)) {
      const auto& rtf =
          registry_.GetComponent<engine::ecs::Transform2DComponent>(relic_);
      if (CirclesOverlap(p_tf.position.x, p_tf.position.y, 24.0f,
                         rtf.position.x, rtf.position.y, 24.0f)) {
        victory_ = true;
        engine::audio::AudioEngine::PlaySfx(sfx_pickup_);
      }
    }

    registry_.FlushDestroyed();
  }

  void Render() {
    // World pass with scrolling camera
    const auto view_proj = engine::math::Matrix4::Orthographic(
        cam_x_, cam_x_ + kScreenW, 0.0f, kScreenH, -1.0f, 1.0f);
    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);

    // Room floor dividers
    for (int r = 0; r < kNumRooms; ++r) {
      const float rx = static_cast<float>(r) * kScreenW;
      const float shade = 0.08f + (r % 2) * 0.03f;
      engine::renderer::PrimitiveRenderer::DrawQuad(
          rx + 8.0f, 8.0f, kScreenW - 16.0f, kScreenH - 16.0f,
          engine::renderer::Color(shade, shade + 0.02f, shade + 0.05f, 1.0f));
    }

    // Braziers
    registry_.GetView<engine::ecs::Transform2DComponent, FireSourceComp>().Each(
        [](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
           const FireSourceComp&) {
          engine::renderer::PrimitiveRenderer::DrawCircle(
              tf.position.x, tf.position.y, 24.0f,
              engine::renderer::Color(0.95f, 0.45f, 0.10f, 1.0f));
          engine::renderer::PrimitiveRenderer::DrawCircle(
              tf.position.x, tf.position.y, 12.0f,
              engine::renderer::Color::Yellow());
        });

    // Crates
    registry_.GetView<engine::ecs::Transform2DComponent, CrateComp>().Each(
        [](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
           const CrateComp&) {
          engine::renderer::PrimitiveRenderer::DrawQuad(
              tf.position.x - 16.0f, tf.position.y - 16.0f, 32.0f, 32.0f,
              engine::renderer::Color(0.55f, 0.35f, 0.18f, 1.0f));
        });

    // Enemies
    registry_.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>()
        .Each([](engine::ecs::EntityId,
                 const engine::ecs::Transform2DComponent& tf,
                 const HealthComp& hp, const EnemyComp&) {
          const auto col = hp.hit_flash > 0.0f
                               ? engine::renderer::Color::White()
                               : engine::renderer::Color(0.85f, 0.22f, 0.28f, 1.0f);
          engine::renderer::PrimitiveRenderer::DrawCircle(tf.position.x,
                                                          tf.position.y, 18.0f,
                                                          col);
        });

    // Projectiles
    registry_.GetView<engine::ecs::Transform2DComponent, ProjectileComp>().Each(
        [](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
           const ProjectileComp&) {
          engine::renderer::PrimitiveRenderer::DrawQuad(
              tf.position.x - 6.0f, tf.position.y - 4.0f, 12.0f, 8.0f,
              engine::renderer::Color::Cyan());
        });

    // OnFire embers on any burning entity!
    registry_.GetView<engine::ecs::Transform2DComponent, OnFireComp>().Each(
        [](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
           const OnFireComp&) {
          engine::renderer::PrimitiveRenderer::DrawCircle(
              tf.position.x, tf.position.y + 12.0f, 9.0f,
              engine::renderer::Color(1.0f, 0.55f, 0.05f, 0.9f));
        });

    // Relic
    if (registry_.IsAlive(relic_)) {
      const auto& rtf =
          registry_.GetComponent<engine::ecs::Transform2DComponent>(relic_);
      engine::renderer::PrimitiveRenderer::DrawCircle(
          rtf.position.x, rtf.position.y, 18.0f,
          engine::renderer::Color::Yellow());
    }

    // Player & sword slash
    const auto& p_tf =
        registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    engine::renderer::PrimitiveRenderer::DrawQuad(
        p_tf.position.x - 14.0f, p_tf.position.y - 14.0f, 28.0f, 28.0f,
        engine::renderer::Color::Green());
    if (slash_timer_ > 0.0f) {
      engine::renderer::PrimitiveRenderer::DrawCircle(
          p_tf.position.x + facing_x_ * 34.0f,
          p_tf.position.y + facing_y_ * 34.0f, 24.0f,
          engine::renderer::Color(0.9f, 0.95f, 1.0f, 0.6f));
    }

    engine::renderer::PrimitiveRenderer::EndBatch();

    // Screen-space HUD pass
    engine::renderer::PrimitiveRenderer::BeginBatch(kScreenW, kScreenH);
    const auto& p_hp = registry_.GetComponent<HealthComp>(player_);
    const int room = static_cast<int>(p_tf.position.x / kScreenW) + 1;
    if (font_) {
      font_->DrawString("HP: " + std::to_string(static_cast<int>(p_hp.hp)) +
                            "  Gems: " + std::to_string(gems_) +
                            "  Room: " + std::to_string(room) + "/5",
                        {16.0f, kScreenH - 28.0f},
                        engine::renderer::Color::White());
      font_->DrawString("WASD: Move | Space: Sword | E: Arrow (shoot through fire!) | ~: Console",
                        {16.0f, 16.0f}, engine::renderer::Color::Cyan());
      if (victory_) {
        font_->DrawString("VICTORY! Relic Claimed!", {320.0f, 280.0f},
                          engine::renderer::Color::Yellow());
      } else if (game_over_) {
        font_->DrawString("GAME OVER!", {380.0f, 280.0f},
                          engine::renderer::Color::Red());
      }
    }
    console_.Render(kScreenW, kScreenH, font_);
    stats_.Render(kScreenW, kScreenH, font_);
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

 private:
  std::shared_ptr<engine::renderer::Font> font_;
  engine::ecs::Registry registry_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;

  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId relic_ = engine::ecs::kNullEntity;
  engine::audio::SoundHandle sfx_shoot_;
  engine::audio::SoundHandle sfx_hit_;
  engine::audio::SoundHandle sfx_pickup_;

  float cam_x_ = 0.0f;
  float facing_x_ = 1.0f;
  float facing_y_ = 0.0f;
  float shoot_cooldown_ = 0.0f;
  float slash_timer_ = 0.0f;
  int keys_ = 0;
  int gems_ = 0;
  bool god_mode_ = false;
  bool game_over_ = false;
  bool victory_ = false;
};

}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Ruins of Aethel - 5-Room Action Adventure (GAME-03)";
  props.width = static_cast<int>(kScreenW);
  props.height = static_cast<int>(kScreenH);
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    return 1;
  }

  engine::audio::AudioEngine::Initialize();
  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  auto font = engine::renderer::Font::Load(
      "thirdparty/fonts/Quicksand-Regular.ttf", 18);
  ActionAdventureGame game(font);

  engine::core::Clock clock;
  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    game.Update(dt);

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.05f, 0.06f, 0.09f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    game.Render();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::PrimitiveRenderer::Shutdown();
  engine::audio::AudioEngine::Shutdown();
  std::cout << "Action Adventure completed (" << frame << " frames)."
            << std::endl;
  return 0;
}
