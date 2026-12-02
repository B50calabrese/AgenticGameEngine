#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

std::string ResolveAssetPath(const std::string& relative) {
  if (std::filesystem::exists(relative)) {
    return relative;
  }
  const std::string parent = "../../" + relative;
  if (std::filesystem::exists(parent)) {
    return parent;
  }
  return relative;
}

// Generates a crisp 4-column x 3-row (128x96) procedural hero sprite sheet:
// Row 0: Idle (cyan knight breathing)
// Row 1: Run (emerald knight striding)
// Row 2: Attack (amber/gold knight sword slash)
std::shared_ptr<engine::renderer::Texture2D> CreateHeroSpriteSheet() {
  constexpr std::uint32_t kCell = 32;
  constexpr std::uint32_t kCols = 4;
  constexpr std::uint32_t kRows = 3;
  constexpr std::uint32_t kW = kCell * kCols;
  constexpr std::uint32_t kH = kCell * kRows;

  std::vector<std::uint8_t> pixels(kW * kH * 4, 0);
  auto put_px = [&](int x, int y, std::uint8_t r, std::uint8_t g,
                    std::uint8_t b, std::uint8_t a) {
    if (x < 0 || y < 0 || x >= static_cast<int>(kW) ||
        y >= static_cast<int>(kH)) {
      return;
    }
    const std::size_t idx =
        (static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
  };
  auto fill_rect = [&](int x0, int y0, int w, int h, std::uint8_t r,
                       std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    for (int y = y0; y < y0 + h; ++y) {
      for (int x = x0; x < x0 + w; ++x) {
        put_px(x, y, r, g, b, a);
      }
    }
  };

  for (int row = 0; row < static_cast<int>(kRows); ++row) {
    for (int col = 0; col < static_cast<int>(kCols); ++col) {
      const int ox = col * static_cast<int>(kCell);
      const int oy = row * static_cast<int>(kCell);
      const int bob = (col % 2 == 1) ? 2 : 0;

      // Body palette per animation row
      std::uint8_t br = 60, bg = 200, bb = 240;
      if (row == 1) {
        br = 60;
        bg = 230;
        bb = 135;
      } else if (row == 2) {
        br = 250;
        bg = 150;
        bb = 45;
      }

      // Legs
      const int stride = (row == 1) ? ((col % 2 == 0) ? 3 : -3) : 0;
      fill_rect(ox + 9 + stride, oy + 4, 5, 8, 45, 55, 75);
      fill_rect(ox + 18 - stride, oy + 4, 5, 8, 45, 55, 75);

      // Torso + Head
      fill_rect(ox + 8, oy + 11 + bob, 16, 11, br, bg, bb);
      fill_rect(ox + 10, oy + 22 + bob, 12, 8, 245, 220, 195);
      // Eyes
      fill_rect(ox + 17, oy + 25 + bob, 2, 2, 20, 25, 35);
      fill_rect(ox + 20, oy + 25 + bob, 2, 2, 20, 25, 35);

      // Attack slash arc on Row 2
      if (row == 2) {
        const int reach = 4 + col * 3;
        fill_rect(ox + 23, oy + 12 + col * 2, reach, 5, 255, 245, 140);
      }
    }
  }

  engine::renderer::TextureSpecification spec;
  spec.width = kW;
  spec.height = kH;
  spec.format = engine::renderer::TextureFormat::RGBA8;
  spec.generate_mips = false;
  auto tex = engine::renderer::Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size()));
  return tex;
}

}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - Milestone 12 Indie Visuals & Audio Demo";
  props.width = 1024;
  props.height = 640;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    std::cerr << "Failed to create window." << std::endl;
    return 1;
  }

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  // 1. AUD-02: Real-time cross-platform miniaudio mixer
  engine::audio::AudioEngine::Initialize();
  engine::audio::AudioEngine::SetMasterVolume(0.6f);
  const auto attack_sfx =
      engine::audio::AudioEngine::LoadSound("m12_attack_sfx");
  const auto burst_sfx = engine::audio::AudioEngine::LoadSound("m12_burst_sfx");

  engine::core::AssetManager::Clear();
  auto font = engine::core::AssetManager::GetFont(
      ResolveAssetPath("thirdparty/fonts/Quicksand-Regular.ttf"), 17);

  // Input Actions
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

  // 2. REND-06: Built-in Material2D shader presets
  std::vector<std::pair<std::string, std::shared_ptr<engine::renderer::Material2D>>>
      materials = {
          {"1: Default", nullptr},
          {"2: HitFlash", engine::renderer::Material2D::CreatePreset(
                              engine::renderer::MaterialPreset::HitFlash)},
          {"3: Outline", engine::renderer::Material2D::CreatePreset(
                             engine::renderer::MaterialPreset::Outline)},
          {"4: Grayscale", engine::renderer::Material2D::CreatePreset(
                               engine::renderer::MaterialPreset::Grayscale)},
          {"5: WaveDistort", engine::renderer::Material2D::CreatePreset(
                                 engine::renderer::MaterialPreset::WaveDistort)},
      };
  std::size_t active_mat_idx = 0;

  // 3. REND-08: TilemapComponent + Greedy Merged AABB Colliders
  engine::renderer::TilemapComponent tilemap;
  tilemap.tile_size = 32.0f;
  tilemap.Resize(28, 13, -1);
  tilemap.solid_tiles.insert(1);
  tilemap.solid_tiles.insert(2);
  tilemap.tile_colors[1] = engine::renderer::Color(0.24f, 0.30f, 0.40f, 1.0f);
  tilemap.tile_colors[2] = engine::renderer::Color(0.32f, 0.48f, 0.38f, 1.0f);

  // Border walls & platforms
  int raw_solid_tiles = 0;
  auto place_solid = [&](int x, int y, int id) {
    if (!tilemap.IsSolid(x, y)) {
      ++raw_solid_tiles;
    }
    tilemap.SetTile(x, y, id);
  };
  for (int x = 0; x < tilemap.width; ++x) {
    place_solid(x, 0, 1);
    place_solid(x, tilemap.height - 1, 1);
  }
  for (int y = 1; y < tilemap.height - 1; ++y) {
    place_solid(0, y, 1);
    place_solid(tilemap.width - 1, y, 1);
  }
  for (int x = 5; x <= 10; ++x) {
    place_solid(x, 4, 2);
  }
  for (int x = 16; x <= 22; ++x) {
    place_solid(x, 7, 2);
  }
  const engine::math::Vector2 map_origin(64.0f, 70.0f);
  const auto merged_colliders =
      engine::renderer::TilemapSystem::BakeMergedColliders(tilemap, map_origin);

  // 4. REND-10 + REND-07: Animated Hero + Attached Particle Emitters (Hierarchy)
  engine::ecs::Registry registry;
  const auto hero = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      hero, engine::math::Vector2(480.0f, 260.0f));
  auto& hero_sp = registry.AddComponent<engine::ecs::SpriteComponent>(hero);
  hero_sp.size = {64.0f, 64.0f};
  hero_sp.texture = CreateHeroSpriteSheet();

  engine::renderer::SpriteAnimation idle_clip;
  idle_clip.frame_count = 4;
  idle_clip.fps = 5.0f;
  idle_clip.loop = true;
  idle_clip.row = 0;
  idle_clip.total_rows = 3;

  engine::renderer::SpriteAnimation run_clip;
  run_clip.frame_count = 4;
  run_clip.fps = 12.0f;
  run_clip.loop = true;
  run_clip.row = 1;
  run_clip.total_rows = 3;

  engine::renderer::SpriteAnimation attack_clip;
  attack_clip.frame_count = 4;
  attack_clip.fps = 14.0f;
  attack_clip.loop = false;
  attack_clip.row = 2;
  attack_clip.total_rows = 3;
  attack_clip.next_clip = "idle";

  hero_sp.clips["idle"] = idle_clip;
  hero_sp.clips["run"] = run_clip;
  hero_sp.clips["attack"] = attack_clip;
  engine::ecs::AnimationSystem::PlayClip(registry, hero, "idle", true);

  std::string last_anim_event = "(none yet - press SPACE to attack)";
  registry.Events().Subscribe(
      hero, "anim_finished", [&](engine::ecs::EntityEvent& ev) {
        last_anim_event = "anim_finished: '" + ev.payload + "' -> '" +
                          engine::ecs::AnimationSystem::GetCurrentClip(
                              registry, hero) +
                          "'";
      });

  // Child footstep dust emitter attached to hero
  const auto dust_entity = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      dust_entity, engine::math::Vector2(32.0f, 6.0f));
  {
    auto& dust =
        registry.AddComponent<engine::renderer::ParticleEmitterComponent>(
            dust_entity);
    dust.config.max_particles = 128;
    dust.config.emit_rate = 0.0f;
    dust.config.min_lifetime = 0.25f;
    dust.config.max_lifetime = 0.45f;
    dust.config.min_speed = 15.0f;
    dust.config.max_speed = 45.0f;
    dust.config.start_size = 7.0f;
    dust.config.end_size = 2.0f;
    dust.config.start_color =
        engine::renderer::Color(0.75f, 0.85f, 0.90f, 0.9f);
    dust.config.end_color = engine::renderer::Color(0.55f, 0.65f, 0.70f, 0.0f);
  }
  engine::ecs::Hierarchy::SetParent(registry, dust_entity, hero);

  // Child attack spark burst emitter
  const auto sparks_entity = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      sparks_entity, engine::math::Vector2(56.0f, 34.0f));
  {
    auto& sparks =
        registry.AddComponent<engine::renderer::ParticleEmitterComponent>(
            sparks_entity);
    sparks.config.max_particles = 256;
    sparks.config.emit_rate = 0.0f;
    sparks.config.min_lifetime = 0.25f;
    sparks.config.max_lifetime = 0.55f;
    sparks.config.min_speed = 90.0f;
    sparks.config.max_speed = 240.0f;
    sparks.config.gravity = {0.0f, -260.0f};
    sparks.config.start_size = 9.0f;
    sparks.config.end_size = 2.0f;
    sparks.config.start_color =
        engine::renderer::Color(1.0f, 0.92f, 0.35f, 1.0f);
    sparks.config.end_color =
        engine::renderer::Color(1.0f, 0.25f, 0.08f, 0.0f);
  }
  engine::ecs::Hierarchy::SetParent(registry, sparks_entity, hero);

  bool show_colliders = true;
  float elapsed = 0.0f;
  float pitch_toggle = 0.0f;
  engine::core::Clock clock;
  int frame = 0;

  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    elapsed += dt;

    Input::Update();

    // Material switching (1-5)
    if (Input::IsActionJustPressed("mat_1")) active_mat_idx = 0;
    if (Input::IsActionJustPressed("mat_2")) active_mat_idx = 1;
    if (Input::IsActionJustPressed("mat_3")) active_mat_idx = 2;
    if (Input::IsActionJustPressed("mat_4")) active_mat_idx = 3;
    if (Input::IsActionJustPressed("mat_5")) active_mat_idx = 4;

    if (Input::IsActionJustPressed("toggle_colliders")) {
      show_colliders = !show_colliders;
    }
    if (Input::IsActionJustPressed("toggle_music")) {
      if (engine::audio::AudioEngine::IsMusicPlaying()) {
        engine::audio::AudioEngine::StopMusic();
      } else {
        engine::audio::AudioEngine::PlayMusic("m12_ambient_loop", true, 0.5f);
      }
    }
    if (Input::IsActionJustPressed("vol_down")) {
      engine::audio::AudioEngine::SetMasterVolume(
          engine::audio::AudioEngine::GetMasterVolume() - 0.1f);
    }
    if (Input::IsActionJustPressed("vol_up")) {
      engine::audio::AudioEngine::SetMasterVolume(
          engine::audio::AudioEngine::GetMasterVolume() + 0.1f);
    }

    // Hero movement & animation state transitions
    auto& hero_tf = registry.GetComponent<engine::ecs::Transform2DComponent>(hero);
    float mx = 0.0f;
    float my = 0.0f;
    if (Input::IsActionPressed("left")) mx -= 1.0f;
    if (Input::IsActionPressed("right")) mx += 1.0f;
    if (Input::IsActionPressed("up")) my += 1.0f;
    if (Input::IsActionPressed("down")) my -= 1.0f;
    const bool moving = (mx != 0.0f || my != 0.0f);
    hero_tf.position.x = std::clamp(hero_tf.position.x + mx * 210.0f * dt,
                                    104.0f, 880.0f);
    hero_tf.position.y = std::clamp(hero_tf.position.y + my * 210.0f * dt,
                                    106.0f, 410.0f);
    auto& dust = registry.GetComponent<engine::renderer::ParticleEmitterComponent>(
        dust_entity);
    auto& sparks =
        registry.GetComponent<engine::renderer::ParticleEmitterComponent>(
            sparks_entity);
    dust.config.emit_rate = moving ? 26.0f : 0.0f;

    const std::string cur_clip =
        engine::ecs::AnimationSystem::GetCurrentClip(registry, hero);
    if (Input::IsActionJustPressed("attack")) {
      engine::ecs::AnimationSystem::PlayClip(registry, hero, "attack", true);
      sparks.EmitBurst(28);
      pitch_toggle = std::fmod(pitch_toggle + 0.12f, 0.36f);
      engine::audio::AudioEngine::PlaySfx(attack_sfx, 0.85f,
                                          0.92f + pitch_toggle);
    } else if (cur_clip != "attack") {
      engine::ecs::AnimationSystem::PlayClip(registry, hero,
                                             moving ? "run" : "idle");
    }

    if (Input::IsActionJustPressed("confetti")) {
      sparks.EmitBurst(48);
      engine::audio::AudioEngine::PlaySfx(burst_sfx, 0.8f, 1.35f);
    }

    // Animate WaveDistort u_Time & HitFlash pulse
    if (materials[4].second) {
      materials[4].second->SetFloat("u_Time", elapsed);
    }
    if (materials[1].second) {
      materials[1].second->SetFloat("u_FlashAmount",
                                    0.5f + 0.45f * std::sin(elapsed * 8.0f));
    }

    engine::ecs::TransformHierarchySystem::Update(registry);
    engine::ecs::AnimationSystem::Update(registry, dt);
    engine::renderer::ParticleSystem::Update(registry, dt);

    // Render
    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());
    engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                                 window->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.06f, 0.08f, 0.12f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(w, h);

    // 1. Tilemap + optional merged collider outlines
    engine::renderer::TilemapSystem::Render(tilemap, map_origin);
    if (show_colliders) {
      for (const auto& box : merged_colliders) {
        engine::renderer::PrimitiveRenderer::DrawRectOutline(
            box.x, box.y, box.width, box.height,
            engine::renderer::Color(0.2f, 0.95f, 0.45f, 0.95f), 2.0f);
      }
    }

    // 2. Hero with selected Material2D shader preset
    engine::renderer::PrimitiveRenderer::SetMaterial(
        materials[active_mat_idx].second);
    {
      const auto& wt =
          registry.GetComponent<engine::ecs::WorldTransform2DComponent>(hero);
      const auto& sp =
          registry.GetComponent<engine::ecs::SpriteComponent>(hero);
      engine::math::Vector2 uv_min, uv_max;
      sp.animation.GetFrameUVs(&uv_min, &uv_max);
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
          wt.position, sp.size, sp.texture, uv_min, uv_max, 0.0f,
          engine::renderer::Color::White());
    }
    engine::renderer::PrimitiveRenderer::ResetMaterial();

    // 3. Particles
    engine::renderer::ParticleSystem::Render(registry);

    // 4. HUD
    if (font) {
      const auto white = engine::renderer::Color::White();
      const auto cyan = engine::renderer::Color(0.35f, 0.92f, 1.0f, 1.0f);
      const auto amber = engine::renderer::Color(1.0f, 0.80f, 0.32f, 1.0f);

      font->DrawString("Milestone 12: Materials, Particles, Tilemap, Multi-Clip Anim & miniaudio",
                       {20.0f, 608.0f}, cyan);
      font->DrawString(
          "[WASD/Arrows] Move (idle/run + dust)  |  [SPACE] Attack (one-shot + sparks + SFX)  |  [P] Burst",
          {20.0f, 582.0f}, white);
      font->DrawString(
          "[1-5] Material Preset  |  [C] Toggle Merged Colliders  |  [M] Toggle Music  |  [ / ] Volume",
          {20.0f, 558.0f}, white);

      const std::string status1 =
          "Material: " + materials[active_mat_idx].first +
          " | Clip: " +
          engine::ecs::AnimationSystem::GetCurrentClip(registry, hero) +
          " | Particles: " +
          std::to_string(dust.active_count + sparks.active_count) +
          " | Tilemap: " + std::to_string(raw_solid_tiles) + " solid -> " +
          std::to_string(merged_colliders.size()) + " merged AABBs";
      font->DrawString(status1, {20.0f, 530.0f}, amber);

      const std::string status2 =
          "Audio (miniaudio " +
          std::string(engine::audio::AudioEngine::IsUsingNullBackend()
                          ? "null"
                          : "hw") +
          "): Music=" +
          (engine::audio::AudioEngine::IsMusicPlaying() ? "ON" : "OFF") +
          " Vol=" +
          std::to_string(static_cast<int>(
              engine::audio::AudioEngine::GetMasterVolume() * 100.0f)) +
          "% Voices=" +
          std::to_string(engine::audio::AudioEngine::GetActiveVoiceCount()) +
          " | " + last_anim_event;
      font->DrawString(status2, {20.0f, 28.0f}, white);
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::audio::AudioEngine::Shutdown();
  engine::core::AssetManager::Clear();
  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Milestone 12 demo completed (" << frame
            << " frames, merged_aabbs=" << merged_colliders.size() << ")."
            << std::endl;
  return 0;
}
