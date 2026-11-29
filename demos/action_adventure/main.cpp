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
constexpr int kGridCols = 3;
constexpr int kGridRows = 3;
constexpr float kWorldW = kScreenW * kGridCols;
constexpr float kWorldH = kScreenH * kGridRows;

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

std::shared_ptr<engine::renderer::Texture2D> MakeTex(
    std::uint32_t w, std::uint32_t h,
    const std::vector<std::uint8_t>& pixels) {
  engine::renderer::TextureSpecification spec;
  spec.width = w;
  spec.height = h;
  spec.format = engine::renderer::TextureFormat::RGBA8;
  spec.generate_mips = false;
  auto tex = engine::renderer::Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size()));
  return tex;
}

std::shared_ptr<engine::renderer::Texture2D> CreateSlimeSheet() {
  std::vector<std::uint8_t> px(32 * 16 * 4, 0);
  auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    int i = (y * 32 + x) * 4;
    px[i] = r; px[i + 1] = g; px[i + 2] = b; px[i + 3] = 255;
  };
  for (int f = 0; f < 2; ++f) {
    int ox = f * 16;
    for (int y = 2; y < 14 - f * 2; ++y) {
      for (int x = 2; x < 14; ++x) {
        if (y == 7 && (x == 5 || x == 10)) put(ox + x, y, 20, 20, 30);
        else put(ox + x, y, 220, 60, 75);
      }
    }
  }
  return MakeTex(32, 16, px);
}

std::shared_ptr<engine::renderer::Texture2D> CreateBrazierSheet() {
  std::vector<std::uint8_t> px(32 * 16 * 4, 0);
  auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    int i = (y * 32 + x) * 4;
    px[i] = r; px[i + 1] = g; px[i + 2] = b; px[i + 3] = 255;
  };
  for (int f = 0; f < 2; ++f) {
    int ox = f * 16;
    for (int y = 2; y < 7; ++y)
      for (int x = 3; x < 13; ++x) put(ox + x, y, 90, 90, 105);
    for (int y = 7; y < 14 + f; ++y)
      for (int x = 5; x < 11; ++x)
        put(ox + x, y, 250, static_cast<uint8_t>(120 + (y - 7) * 18), 20);
  }
  return MakeTex(32, 16, px);
}

std::shared_ptr<engine::renderer::Texture2D> CreateCrateTex() {
  std::vector<std::uint8_t> px(16 * 16 * 4, 0);
  for (int y = 1; y < 15; ++y) {
    for (int x = 1; x < 15; ++x) {
      int i = (y * 16 + x) * 4;
      bool border = (x == 1 || x == 14 || y == 1 || y == 14 || x == y);
      px[i] = border ? 100 : 155;
      px[i + 1] = border ? 60 : 98;
      px[i + 2] = border ? 30 : 48;
      px[i + 3] = 255;
    }
  }
  return MakeTex(16, 16, px);
}

std::shared_ptr<engine::renderer::Texture2D> CreateArrowTex() {
  std::vector<std::uint8_t> px(16 * 8 * 4, 0);
  for (int x = 2; x < 12; ++x) {
    int i = (4 * 16 + x) * 4;
    px[i] = 200; px[i + 1] = 170; px[i + 2] = 120; px[i + 3] = 255;
  }
  for (int y = 2; y < 7; ++y) {
    int i = (y * 16 + 12) * 4;
    px[i] = 220; px[i + 1] = 230; px[i + 2] = 245; px[i + 3] = 255;
  }
  return MakeTex(16, 8, px);
}

std::shared_ptr<engine::renderer::Texture2D> CreateRelicTex() {
  std::vector<std::uint8_t> px(16 * 16 * 4, 0);
  for (int y = 3; y < 13; ++y) {
    for (int x = 3; x < 13; ++x) {
      int i = (y * 16 + x) * 4;
      px[i] = 250; px[i + 1] = 215; px[i + 2] = 40; px[i + 3] = 255;
    }
  }
  return MakeTex(16, 16, px);
}

std::shared_ptr<engine::renderer::Texture2D> CreateSwordTex() {
  std::vector<std::uint8_t> px(16 * 32 * 4, 0);
  auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    int i = (y * 16 + x) * 4;
    px[i] = r; px[i + 1] = g; px[i + 2] = b; px[i + 3] = 255;
  };
  // Hilt (bottom)
  for (int y = 2; y < 7; ++y)
    for (int x = 7; x <= 8; ++x) put(x, y, 130, 75, 35);
  // Gold crossguard
  for (int y = 7; y < 9; ++y)
    for (int x = 4; x <= 11; ++x) put(x, y, 240, 195, 50);
  // Silver blade
  for (int y = 9; y < 29; ++y)
    for (int x = 6; x <= 9; ++x)
      put(x, y, x <= 7 ? 210 : 240, x <= 7 ? 220 : 245, 255);
  return MakeTex(16, 32, px);
}

class ActionAdventureGame {
 public:
  ActionAdventureGame(std::shared_ptr<engine::renderer::Font> font)
      : font_(std::move(font)) {
    hero_tex_ = engine::renderer::Texture2D::Create(
        "demos/sprite_anim_demo/hero_run.png");
    slime_tex_ = engine::renderer::Texture2D::Create(
        "demos/action_adventure/enemy_run.png");
    if (!slime_tex_ || !slime_tex_->IsLoaded()) {
      slime_tex_ = CreateSlimeSheet();
    }
    brazier_tex_ = CreateBrazierSheet();
    crate_tex_ = CreateCrateTex();
    arrow_tex_ = CreateArrowTex();
    relic_tex_ = CreateRelicTex();
    sword_tex_ = CreateSwordTex();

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
    cam_x_ = kScreenW;
    cam_y_ = kScreenH;
    game_over_ = false;
    victory_ = false;

    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Player");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(kScreenW + 480.0f, kScreenH + 270.0f));
    registry_.AddComponent<HealthComp>(player_, 100.0f, 100.0f, 0.0f);

    // 5 rooms in a 4-directional cross: Center(1,1), North(1,2), South(1,0), West(0,1), East(2,1)
    const int room_coords[5][2] = {{1, 1}, {1, 2}, {1, 0}, {0, 1}, {2, 1}};
    for (int r = 0; r < 5; ++r) {
      const float rx = static_cast<float>(room_coords[r][0]) * kScreenW;
      const float ry = static_cast<float>(room_coords[r][1]) * kScreenH;

      // Lit brazier in each room
      auto brazier = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          brazier, engine::math::Vector2(rx + 360.0f, ry + 270.0f));
      registry_.AddComponent<FireSourceComp>(brazier, 40.0f);

      // Flammable wooden crate
      auto crate = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          crate, engine::math::Vector2(rx + 540.0f, ry + 160.0f));
      registry_.AddComponent<FlammableComp>(crate, true);
      registry_.AddComponent<HealthComp>(crate, 30.0f, 30.0f, 0.0f);
      registry_.AddComponent<CrateComp>(crate);

      // Enemies per room
      const int enemy_count = 2 + r;
      for (int i = 0; i < enemy_count; ++i) {
        auto enemy = registry_.CreateEntity();
        registry_.AddComponent<engine::ecs::Transform2DComponent>(
            enemy,
            engine::math::Vector2(
                rx + 220.0f + static_cast<float>((i * 140) % 520),
                ry + 120.0f + static_cast<float>((i * 110) % 300)));
        registry_.AddComponent<HealthComp>(enemy, 45.0f + r * 10.0f,
                                           45.0f + r * 10.0f, 0.0f);
        registry_.AddComponent<FlammableComp>(enemy, true);
        registry_.AddComponent<EnemyComp>(enemy, 65.0f + r * 8.0f, r);
      }
    }

    // Relic in East Sanctum (2, 1)
    relic_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        relic_, engine::math::Vector2(2.0f * kScreenW + 760.0f,
                                      kScreenH + 270.0f));
    registry_.AddComponent<PickupComp>(relic_, true, 100);
  }

  void Update(float dt) {
    stats_.Update(dt);
    console_.Update();
    hero_anim_.Update(dt);
    slime_anim_.Update(dt);
    brazier_anim_.Update(dt);

    if (on_title_) {
      if (engine::input::Input::IsKeyPressed(engine::input::KeyCode::Enter) ||
          engine::input::Input::IsKeyPressed(engine::input::KeyCode::Space)) {
        on_title_ = false;
      }
      return;
    }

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
                                   kWorldH - 24.0f);
    }

    // Smooth 4-directional scrolling camera
    const float target_cam_x =
        std::clamp(p_tf.position.x - kScreenW * 0.5f, 0.0f, kWorldW - kScreenW);
    const float target_cam_y =
        std::clamp(p_tf.position.y - kScreenH * 0.5f, 0.0f, kWorldH - kScreenH);
    cam_x_ += (target_cam_x - cam_x_) * std::min(1.0f, dt * 6.0f);
    cam_y_ += (target_cam_y - cam_y_) * std::min(1.0f, dt * 6.0f);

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
    if (on_title_) {
      engine::renderer::PrimitiveRenderer::ResetStats();
      engine::renderer::PrimitiveRenderer::BeginBatch(kScreenW, kScreenH);
      ui_.BeginFrame(kScreenH);

      ui_.Panel({220.0f, 110.0f, 520.0f, 340.0f},
                engine::renderer::Color(0.11f, 0.13f, 0.19f, 0.95f),
                engine::renderer::Color(0.45f, 0.60f, 0.85f, 1.0f), 2.5f);

      if (hero_tex_ && hero_tex_->IsLoaded()) {
        engine::math::Vector2 uv0, uv1;
        hero_anim_.GetFrameUVs(&uv0, &uv1);
        engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
            {448.0f, 275.0f}, {64.0f, 110.0f}, hero_tex_, uv0, uv1);
      }

      if (font_) {
        font_->DrawString("RUINS OF AETHEL", {395.0f, 405.0f},
                          engine::renderer::Color::Yellow());
        font_->DrawString("5-Room Action Adventure (ECS + Fire)",
                          {320.0f, 235.0f}, engine::renderer::Color::Cyan());
      }

      if (ui_.Button("play", {360.0f, 145.0f, 240.0f, 50.0f}, "PLAY GAME",
                     font_)) {
        on_title_ = false;
      }

      ui_.EndFrame();
      engine::renderer::PrimitiveRenderer::EndBatch();
      return;
    }

    // World pass with 4-directional scrolling camera
    const auto view_proj = engine::math::Matrix4::Orthographic(
        cam_x_, cam_x_ + kScreenW, cam_y_, cam_y_ + kScreenH, -1.0f, 1.0f);
    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);

    // 5-room cross floor tiles
    const int room_coords[5][2] = {{1, 1}, {1, 2}, {1, 0}, {0, 1}, {2, 1}};
    for (int r = 0; r < 5; ++r) {
      const float rx = static_cast<float>(room_coords[r][0]) * kScreenW;
      const float ry = static_cast<float>(room_coords[r][1]) * kScreenH;
      const float shade = 0.08f + (r % 2) * 0.03f;
      engine::renderer::PrimitiveRenderer::DrawQuad(
          rx + 8.0f, ry + 8.0f, kScreenW - 16.0f, kScreenH - 16.0f,
          engine::renderer::Color(shade, shade + 0.02f, shade + 0.05f, 1.0f));
    }

    // Braziers (animated sprite)
    engine::math::Vector2 b_uv0, b_uv1;
    brazier_anim_.GetFrameUVs(&b_uv0, &b_uv1);
    registry_.GetView<engine::ecs::Transform2DComponent, FireSourceComp>().Each(
        [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
            const FireSourceComp&) {
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              {tf.position.x - 20.0f, tf.position.y - 20.0f}, {40.0f, 40.0f},
              brazier_tex_, b_uv0, b_uv1);
        });

    // Crates (sprite)
    registry_.GetView<engine::ecs::Transform2DComponent, CrateComp>().Each(
        [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
            const CrateComp&) {
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              {tf.position.x - 16.0f, tf.position.y - 16.0f}, {32.0f, 32.0f},
              crate_tex_);
        });

    // Enemies (animated slime sprite)
    engine::math::Vector2 s_uv0, s_uv1;
    slime_anim_.GetFrameUVs(&s_uv0, &s_uv1);
    registry_.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>()
        .Each([&](engine::ecs::EntityId,
                  const engine::ecs::Transform2DComponent& tf,
                  const HealthComp& hp, const EnemyComp&) {
          const auto col = hp.hit_flash > 0.0f
                               ? engine::renderer::Color::Yellow()
                               : engine::renderer::Color::White();
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              {tf.position.x - 18.0f, tf.position.y - 18.0f}, {36.0f, 36.0f},
              slime_tex_, s_uv0, s_uv1, 0.0f, col);
        });

    // Projectiles (arrow sprite rotated along velocity)
    registry_.GetView<engine::ecs::Transform2DComponent, VelocityComp, ProjectileComp>()
        .Each([&](engine::ecs::EntityId,
                  const engine::ecs::Transform2DComponent& tf,
                  const VelocityComp& vel, const ProjectileComp&) {
          const float angle = std::atan2(vel.vy, vel.vx);
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              {tf.position.x - 10.0f, tf.position.y - 5.0f}, {20.0f, 10.0f},
              arrow_tex_, {0.0f, 0.0f}, {1.0f, 1.0f}, angle);
        });

    // OnFire embers on any burning entity!
    registry_.GetView<engine::ecs::Transform2DComponent, OnFireComp>().Each(
        [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
            const OnFireComp&) {
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              {tf.position.x - 12.0f, tf.position.y + 4.0f}, {24.0f, 24.0f},
              brazier_tex_, b_uv0, b_uv1);
        });

    // Relic (sprite)
    if (registry_.IsAlive(relic_)) {
      const auto& rtf =
          registry_.GetComponent<engine::ecs::Transform2DComponent>(relic_);
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
          {rtf.position.x - 18.0f, rtf.position.y - 18.0f}, {36.0f, 36.0f},
          relic_tex_);
    }

    // Player (animated hero sprite, flipped horizontally when facing left) & sword slash
    const auto& p_tf =
        registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    if (hero_tex_ && hero_tex_->IsLoaded()) {
      engine::math::Vector2 h_uv0, h_uv1;
      hero_anim_.GetFrameUVs(&h_uv0, &h_uv1);
      if (facing_x_ < -0.1f) {
        std::swap(h_uv0.x, h_uv1.x);
      }
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
          {p_tf.position.x - 14.0f, p_tf.position.y - 24.0f}, {28.0f, 48.0f},
          hero_tex_, h_uv0, h_uv1);
    } else {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          p_tf.position.x - 14.0f, p_tf.position.y - 14.0f, 28.0f, 28.0f,
          engine::renderer::Color::Green());
    }
    if (slash_timer_ > 0.0f) {
      const float sword_angle = std::atan2(facing_y_, facing_x_) - 1.5708f;
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
          {p_tf.position.x + facing_x_ * 28.0f - 10.0f,
           p_tf.position.y + facing_y_ * 28.0f - 22.0f},
          {20.0f, 44.0f}, sword_tex_, {0.0f, 0.0f}, {1.0f, 1.0f},
          sword_angle);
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
  std::shared_ptr<engine::renderer::Texture2D> hero_tex_;
  std::shared_ptr<engine::renderer::Texture2D> slime_tex_;
  std::shared_ptr<engine::renderer::Texture2D> brazier_tex_;
  std::shared_ptr<engine::renderer::Texture2D> crate_tex_;
  std::shared_ptr<engine::renderer::Texture2D> arrow_tex_;
  std::shared_ptr<engine::renderer::Texture2D> relic_tex_;
  std::shared_ptr<engine::renderer::Texture2D> sword_tex_;
  engine::renderer::SpriteAnimation hero_anim_{4, 8.0f};
  engine::renderer::SpriteAnimation slime_anim_{4, 6.0f};
  engine::renderer::SpriteAnimation brazier_anim_{2, 6.0f};
  engine::ui::UIContext ui_;
  bool on_title_ = true;

  engine::ecs::Registry registry_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;

  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId relic_ = engine::ecs::kNullEntity;
  engine::audio::SoundHandle sfx_shoot_;
  engine::audio::SoundHandle sfx_hit_;
  engine::audio::SoundHandle sfx_pickup_;

  float cam_x_ = 0.0f;
  float cam_y_ = 0.0f;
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
