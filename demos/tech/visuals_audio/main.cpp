#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../../common/demo_assets.h"

class M12DemoApp : public engine::app::Application {
 public:
  explicit M12DemoApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::audio::AudioEngine::SetMasterVolume(0.6f);
    attack_sfx_ = engine::audio::AudioEngine::LoadSound("m12_attack_sfx");
    burst_sfx_ = engine::audio::AudioEngine::LoadSound("m12_burst_sfx");

    engine::assets::AssetManager::Clear();
    font_ = engine::assets::AssetManager::GetFont(
        engine::assets::AssetManager::ResolvePath("thirdparty/fonts/Quicksand-Regular.ttf"), 17);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("attack", {KeyCode::Space});
    Input::BindAction("confetti", {KeyCode::P});
    Input::BindAction("toggle_colliders", {KeyCode::C});
    Input::BindAction("toggle_music", {KeyCode::M});
    Input::BindAction("vol_down", {KeyCode::LeftBracket});
    Input::BindAction("vol_up", {KeyCode::RightBracket});
    Input::BindAction("mat_1", {KeyCode::D1});
    Input::BindAction("mat_2", {KeyCode::D2});
    Input::BindAction("mat_3", {KeyCode::D3});
    Input::BindAction("mat_4", {KeyCode::D4});
    Input::BindAction("mat_5", {KeyCode::D5});

    materials_ = {
        {"1: Default", nullptr},
        {"2: HitFlash", engine::renderer::draw2d::Material2D::CreatePreset(
                            engine::renderer::draw2d::MaterialPreset::HitFlash)},
        {"3: Outline", engine::renderer::draw2d::Material2D::CreatePreset(
                           engine::renderer::draw2d::MaterialPreset::Outline)},
        {"4: Grayscale", engine::renderer::draw2d::Material2D::CreatePreset(
                             engine::renderer::draw2d::MaterialPreset::Grayscale)},
        {"5: WaveDistort", engine::renderer::draw2d::Material2D::CreatePreset(
                               engine::renderer::draw2d::MaterialPreset::WaveDistort)},
    };

    tilemap_.tile_size = 32.0f;
    tilemap_.Resize(28, 13, -1);
    tilemap_.solid_tiles.insert(1);
    tilemap_.solid_tiles.insert(2);
    tilemap_.tile_colors[1] = engine::renderer::draw2d::Color(0.24f, 0.30f, 0.40f, 1.0f);
    tilemap_.tile_colors[2] = engine::renderer::draw2d::Color(0.32f, 0.48f, 0.38f, 1.0f);

    auto place_solid = [&](int x, int y, int id) {
      if (!tilemap_.IsSolid(x, y)) {
        ++raw_solid_tiles_;
      }
      tilemap_.SetTile(x, y, id);
    };
    for (int x = 0; x < tilemap_.width; ++x) {
      place_solid(x, 0, 1);
      place_solid(x, tilemap_.height - 1, 1);
    }
    for (int y = 1; y < tilemap_.height - 1; ++y) {
      place_solid(0, y, 1);
      place_solid(tilemap_.width - 1, y, 1);
    }
    for (int x = 5; x <= 10; ++x) {
      place_solid(x, 4, 2);
    }
    for (int x = 16; x <= 22; ++x) {
      place_solid(x, 7, 2);
    }
    merged_colliders_ =
        engine::renderer::tilemap::TilemapSystem::BakeMergedColliders(tilemap_, map_origin_);

    hero_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        hero_, engine::math::Vector2(480.0f, 260.0f));
    auto& hero_sp = registry_.AddComponent<engine::ecs::SpriteComponent>(hero_);
    hero_sp.size = {64.0f, 64.0f};
    hero_sp.texture = demo_assets::CreateHeroSpriteSheet();

    engine::renderer::sprites::SpriteAnimation idle_clip;
    idle_clip.frame_count = 4;
    idle_clip.fps = 5.0f;
    idle_clip.loop = true;
    idle_clip.row = 0;
    idle_clip.total_rows = 3;

    engine::renderer::sprites::SpriteAnimation run_clip;
    run_clip.frame_count = 4;
    run_clip.fps = 12.0f;
    run_clip.loop = true;
    run_clip.row = 1;
    run_clip.total_rows = 3;

    engine::renderer::sprites::SpriteAnimation attack_clip;
    attack_clip.frame_count = 4;
    attack_clip.fps = 14.0f;
    attack_clip.loop = false;
    attack_clip.row = 2;
    attack_clip.total_rows = 3;
    attack_clip.next_clip = "idle";

    hero_sp.clips["idle"] = idle_clip;
    hero_sp.clips["run"] = run_clip;
    hero_sp.clips["attack"] = attack_clip;
    engine::ecs::AnimationSystem::PlayClip(registry_, hero_, "idle", true);

    registry_.Events().Subscribe(hero_, "anim_finished", [&](engine::ecs::EntityEvent& ev) {
      last_anim_event_ = "anim_finished: '" + ev.payload + "' -> '" +
                         engine::ecs::AnimationSystem::GetCurrentClip(registry_, hero_) + "'";
    });

    dust_entity_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(dust_entity_,
                                                              engine::math::Vector2(32.0f, 6.0f));
    {
      auto& dust = registry_.AddComponent<engine::ecs::ParticleEmitterComponent>(dust_entity_);
      dust.config.max_particles = 128;
      dust.config.emit_rate = 0.0f;
      dust.config.min_lifetime = 0.25f;
      dust.config.max_lifetime = 0.45f;
      dust.config.min_speed = 15.0f;
      dust.config.max_speed = 45.0f;
      dust.config.start_size = 7.0f;
      dust.config.end_size = 2.0f;
      dust.config.start_color = engine::renderer::draw2d::Color(0.75f, 0.85f, 0.90f, 0.9f);
      dust.config.end_color = engine::renderer::draw2d::Color(0.55f, 0.65f, 0.70f, 0.0f);
    }
    engine::ecs::Hierarchy::SetParent(registry_, dust_entity_, hero_);

    sparks_entity_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(sparks_entity_,
                                                              engine::math::Vector2(56.0f, 34.0f));
    {
      auto& sparks = registry_.AddComponent<engine::ecs::ParticleEmitterComponent>(sparks_entity_);
      sparks.config.max_particles = 256;
      sparks.config.emit_rate = 0.0f;
      sparks.config.min_lifetime = 0.25f;
      sparks.config.max_lifetime = 0.55f;
      sparks.config.min_speed = 90.0f;
      sparks.config.max_speed = 240.0f;
      sparks.config.gravity = {0.0f, -260.0f};
      sparks.config.start_size = 9.0f;
      sparks.config.end_size = 2.0f;
      sparks.config.start_color = engine::renderer::draw2d::Color(1.0f, 0.92f, 0.35f, 1.0f);
      sparks.config.end_color = engine::renderer::draw2d::Color(1.0f, 0.25f, 0.08f, 0.0f);
    }
    engine::ecs::Hierarchy::SetParent(registry_, sparks_entity_, hero_);
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;
    elapsed_ += dt;

    if (Input::IsActionJustPressed("mat_1")) {
      active_mat_idx_ = 0;
    }
    if (Input::IsActionJustPressed("mat_2")) {
      active_mat_idx_ = 1;
    }
    if (Input::IsActionJustPressed("mat_3")) {
      active_mat_idx_ = 2;
    }
    if (Input::IsActionJustPressed("mat_4")) {
      active_mat_idx_ = 3;
    }
    if (Input::IsActionJustPressed("mat_5")) {
      active_mat_idx_ = 4;
    }

    if (Input::IsActionJustPressed("toggle_colliders")) {
      show_colliders_ = !show_colliders_;
    }
    if (Input::IsActionJustPressed("toggle_music")) {
      if (engine::audio::AudioEngine::IsMusicPlaying()) {
        engine::audio::AudioEngine::StopMusic();
      } else {
        engine::audio::AudioEngine::PlayMusic("m12_ambient_loop", true, 0.5f);
      }
    }
    if (Input::IsActionJustPressed("vol_down")) {
      engine::audio::AudioEngine::SetMasterVolume(engine::audio::AudioEngine::GetMasterVolume() -
                                                  0.1f);
    }
    if (Input::IsActionJustPressed("vol_up")) {
      engine::audio::AudioEngine::SetMasterVolume(engine::audio::AudioEngine::GetMasterVolume() +
                                                  0.1f);
    }

    auto& hero_tf = registry_.GetComponent<engine::ecs::Transform2DComponent>(hero_);
    float mx = 0.0f;
    float my = 0.0f;
    if (Input::IsActionPressed("left")) {
      mx -= 1.0f;
    }
    if (Input::IsActionPressed("right")) {
      mx += 1.0f;
    }
    if (Input::IsActionPressed("up")) {
      my += 1.0f;
    }
    if (Input::IsActionPressed("down")) {
      my -= 1.0f;
    }
    const bool moving = (mx != 0.0f || my != 0.0f);
    hero_tf.position.x = std::clamp(hero_tf.position.x + mx * 210.0f * dt, 104.0f, 880.0f);
    hero_tf.position.y = std::clamp(hero_tf.position.y + my * 210.0f * dt, 106.0f, 410.0f);
    auto& dust = registry_.GetComponent<engine::ecs::ParticleEmitterComponent>(dust_entity_);
    auto& sparks = registry_.GetComponent<engine::ecs::ParticleEmitterComponent>(sparks_entity_);
    dust.config.emit_rate = moving ? 26.0f : 0.0f;

    const std::string cur_clip = engine::ecs::AnimationSystem::GetCurrentClip(registry_, hero_);
    if (Input::IsActionJustPressed("attack")) {
      engine::ecs::AnimationSystem::PlayClip(registry_, hero_, "attack", true);
      sparks.EmitBurst(28);
      pitch_toggle_ = std::fmod(pitch_toggle_ + 0.12f, 0.36f);
      engine::audio::AudioEngine::PlaySfx(attack_sfx_, 0.85f, 0.92f + pitch_toggle_);
    } else if (cur_clip != "attack") {
      engine::ecs::AnimationSystem::PlayClip(registry_, hero_, moving ? "run" : "idle");
    }

    if (Input::IsActionJustPressed("confetti")) {
      sparks.EmitBurst(48);
      engine::audio::AudioEngine::PlaySfx(burst_sfx_, 0.8f, 1.35f);
    }

    if (materials_[4].second) {
      materials_[4].second->SetFloat("u_Time", elapsed_);
    }
    if (materials_[1].second) {
      materials_[1].second->SetFloat("u_FlashAmount", 0.5f + 0.45f * std::sin(elapsed_ * 8.0f));
    }

    engine::ecs::TransformHierarchySystem::Update(registry_);
    engine::ecs::AnimationSystem::Update(registry_, dt);
    engine::ecs::ParticleSystem::Update(registry_, dt);
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);

    engine::renderer::tilemap::TilemapSystem::Render(tilemap_, map_origin_);
    if (show_colliders_) {
      for (const auto& box : merged_colliders_) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
            box.x, box.y, box.width, box.height,
            engine::renderer::draw2d::Color(0.2f, 0.95f, 0.45f, 0.95f), 2.0f);
      }
    }

    engine::renderer::draw2d::PrimitiveRenderer::SetMaterial(materials_[active_mat_idx_].second);
    {
      const auto& wt = registry_.GetComponent<engine::ecs::WorldTransform2DComponent>(hero_);
      const auto& sp = registry_.GetComponent<engine::ecs::SpriteComponent>(hero_);
      engine::math::Vector2 uv_min, uv_max;
      sp.animation.GetFrameUVs(&uv_min, &uv_max);
      engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
          wt.position, sp.size, sp.texture, uv_min, uv_max, 0.0f,
          engine::renderer::draw2d::Color::White());
    }
    engine::renderer::draw2d::PrimitiveRenderer::ResetMaterial();

    engine::ecs::ParticleSystem::Render(registry_);

    if (font_) {
      const auto white = engine::renderer::draw2d::Color::White();
      const auto cyan = engine::renderer::draw2d::Color(0.35f, 0.92f, 1.0f, 1.0f);
      const auto amber = engine::renderer::draw2d::Color(1.0f, 0.80f, 0.32f, 1.0f);

      const auto& dust =
          registry_.GetComponent<engine::ecs::ParticleEmitterComponent>(dust_entity_);
      const auto& sparks =
          registry_.GetComponent<engine::ecs::ParticleEmitterComponent>(sparks_entity_);

      font_->DrawString("Milestone 12: Materials, Particles, Tilemap, Multi-Clip Anim & miniaudio",
                        {20.0f, 608.0f}, cyan);
      font_->DrawString(
          "[WASD/Arrows] Move (idle/run + dust)  |  [SPACE] Attack (one-shot + sparks + SFX)  |  "
          "[P] Burst",
          {20.0f, 582.0f}, white);
      font_->DrawString(
          "[1-5] Material Preset  |  [C] Toggle Merged Colliders  |  [M] Toggle Music  |  [ / ] "
          "Volume",
          {20.0f, 558.0f}, white);

      const std::string status1 =
          "Material: " + materials_[active_mat_idx_].first +
          " | Clip: " + engine::ecs::AnimationSystem::GetCurrentClip(registry_, hero_) +
          " | Particles: " + std::to_string(dust.active_count + sparks.active_count) +
          " | Tilemap: " + std::to_string(raw_solid_tiles_) + " solid -> " +
          std::to_string(merged_colliders_.size()) + " merged AABBs";
      font_->DrawString(status1, {20.0f, 530.0f}, amber);

      const std::string status2 =
          "Audio (miniaudio " +
          std::string(engine::audio::AudioEngine::IsUsingNullBackend() ? "null" : "hw") +
          "): Music=" + (engine::audio::AudioEngine::IsMusicPlaying() ? "ON" : "OFF") + " Vol=" +
          std::to_string(static_cast<int>(engine::audio::AudioEngine::GetMasterVolume() * 100.0f)) +
          "% Voices=" + std::to_string(engine::audio::AudioEngine::GetActiveVoiceCount()) + " | " +
          last_anim_event_;
      font_->DrawString(status2, {20.0f, 28.0f}, white);
    }

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    materials_.clear();
    tilemap_.tileset.reset();
    registry_ = engine::ecs::Registry();
    font_.reset();
    std::cout << "Milestone 12 demo completed (merged_aabbs=" << merged_colliders_.size() << ")."
              << std::endl;
  }

 private:
  engine::audio::SoundHandle attack_sfx_{};
  engine::audio::SoundHandle burst_sfx_{};
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  std::vector<std::pair<std::string, std::shared_ptr<engine::renderer::draw2d::Material2D>>>
      materials_;
  std::size_t active_mat_idx_ = 0;
  engine::renderer::tilemap::Tilemap tilemap_;
  int raw_solid_tiles_ = 0;
  const engine::math::Vector2 map_origin_{64.0f, 70.0f};
  std::vector<engine::renderer::tilemap::TileColliderRect> merged_colliders_;
  engine::ecs::Registry registry_;
  engine::ecs::EntityId hero_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId dust_entity_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId sparks_entity_ = engine::ecs::kNullEntity;
  std::string last_anim_event_ = "(none yet - press SPACE to attack)";
  bool show_colliders_ = true;
  float elapsed_ = 0.0f;
  float pitch_toggle_ = 0.0f;
};

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Agentic Game Engine - Milestone 12 Indie Visuals & Audio Demo";
  config.width = 1024;
  config.height = 640;
  config.enable_audio = true;
  config.clear_color = engine::renderer::draw2d::Color(0.06f, 0.08f, 0.12f, 1.0f);
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  M12DemoApp app(std::move(config));
  return app.Run();
}
