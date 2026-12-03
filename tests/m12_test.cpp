#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "engine/audio/audio_engine.h"
#include "engine/ecs/animation_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/renderer/material.h"
#include "engine/renderer/particle_system.h"
#include "engine/renderer/tilemap.h"

TEST(MaterialTest, UniformStorageAndDefaults) {
  engine::renderer::Material2D mat(nullptr, "UnitTestMat");
  EXPECT_EQ(mat.GetName(), "UnitTestMat");
  EXPECT_FLOAT_EQ(mat.GetFloat("u_Missing", 1.5f), 1.5f);

  mat.SetFloat("u_FlashAmount", 0.85f);
  mat.SetInt("u_Mode", 3);
  EXPECT_FLOAT_EQ(mat.GetFloat("u_FlashAmount"), 0.85f);
  EXPECT_EQ(mat.GetInt("u_Mode"), 3);
}

TEST(ParticleSystemTest, BurstEmissionAndLifetimeExpiry) {
  engine::ecs::Registry reg;
  const auto e = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(
      e, engine::math::Vector2(100.0f, 200.0f));
  auto& emitter =
      reg.AddComponent<engine::renderer::ParticleEmitterComponent>(e);
  emitter.config.max_particles = 32;
  emitter.config.emit_rate = 0.0f;
  emitter.config.min_lifetime = 0.2f;
  emitter.config.max_lifetime = 0.2f;

  emitter.EmitBurst(10);
  engine::renderer::ParticleSystem::Update(reg, 0.05f);
  EXPECT_EQ(emitter.active_count, 10u);

  // Advance past lifetime -> all particles expire
  engine::renderer::ParticleSystem::Update(reg, 0.25f);
  EXPECT_EQ(emitter.active_count, 0u);
}

TEST(TilemapTest, GreedyColliderMergingReducesBoxCount) {
  engine::renderer::TilemapComponent map;
  map.tile_size = 32.0f;
  map.Resize(10, 4, -1);
  map.solid_tiles.insert(1);

  // Solid 10x2 floor across rows 0 and 1 (20 solid tiles -> should merge to 1 box!)
  for (int y = 0; y < 2; ++y) {
    for (int x = 0; x < 10; ++x) {
      map.SetTile(x, y, 1);
    }
  }
  // Plus a 2x1 floating platform at (4..5, 3) -> 1 more box (total 2 boxes vs 22 tiles)
  map.SetTile(4, 3, 1);
  map.SetTile(5, 3, 1);

  const auto boxes = engine::renderer::TilemapSystem::BakeMergedColliders(map);
  ASSERT_EQ(boxes.size(), 2u);
  EXPECT_FLOAT_EQ(boxes[0].x, 0.0f);
  EXPECT_FLOAT_EQ(boxes[0].y, 0.0f);
  EXPECT_FLOAT_EQ(boxes[0].width, 320.0f);
  EXPECT_FLOAT_EQ(boxes[0].height, 64.0f);

  EXPECT_FLOAT_EQ(boxes[1].x, 128.0f);
  EXPECT_FLOAT_EQ(boxes[1].y, 96.0f);
  EXPECT_FLOAT_EQ(boxes[1].width, 64.0f);
  EXPECT_FLOAT_EQ(boxes[1].height, 32.0f);
}

TEST(AnimationSystemTest, NonLoopingClipEmitsAnimFinishedAndTransitions) {
  engine::ecs::Registry reg;
  const auto hero = reg.CreateEntity();
  auto& sp = reg.AddComponent<engine::ecs::SpriteComponent>(hero);

  engine::renderer::SpriteAnimation idle;
  idle.frame_count = 4;
  idle.fps = 6.0f;
  idle.loop = true;
  idle.row = 0;
  idle.total_rows = 3;

  engine::renderer::SpriteAnimation attack;
  attack.frame_count = 4;
  attack.fps = 10.0f;  // 0.1s per frame -> finishes after 0.4s
  attack.loop = false;
  attack.row = 2;
  attack.total_rows = 3;
  attack.next_clip = "idle";

  sp.clips["idle"] = idle;
  sp.clips["attack"] = attack;

  std::vector<std::string> finished_clips;
  reg.Events().Subscribe(
      hero, "anim_finished",
      [&](engine::ecs::EntityEvent& ev) { finished_clips.push_back(ev.payload); });

  ASSERT_TRUE(engine::ecs::AnimationSystem::PlayClip(reg, hero, "attack"));
  EXPECT_EQ(engine::ecs::AnimationSystem::GetCurrentClip(reg, hero), "attack");

  // Advance 0.5s -> attack completes, auto-transitions to idle, emits anim_finished
  engine::ecs::AnimationSystem::Update(reg, 0.5f);
  ASSERT_EQ(finished_clips.size(), 1u);
  EXPECT_EQ(finished_clips[0], "attack");
  EXPECT_EQ(engine::ecs::AnimationSystem::GetCurrentClip(reg, hero), "idle");

  // Multi-row UV check on row 0 of 3 rows
  engine::math::Vector2 uv_min, uv_max;
  sp.animation.GetFrameUVs(&uv_min, &uv_max);
  EXPECT_NEAR(uv_min.y, 0.0f, 1e-5f);
  EXPECT_NEAR(uv_max.y, 1.0f / 3.0f, 1e-5f);
}

TEST(AudioEngineTest, MiniaudioInitLoadVolumeAndShutdown) {
  ASSERT_TRUE(engine::audio::AudioEngine::Initialize());
  EXPECT_TRUE(engine::audio::AudioEngine::IsInitialized());

  engine::audio::AudioEngine::SetMasterVolume(0.65f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMasterVolume(), 0.65f);

  const auto sfx = engine::audio::AudioEngine::LoadSound("procedural_m12_sfx");
  EXPECT_TRUE(sfx.IsValid());
  engine::audio::AudioEngine::PlaySfx(sfx, 0.8f, 1.2f);

  EXPECT_TRUE(engine::audio::AudioEngine::PlayMusic("procedural_m12_bgm", true,
                                                    0.4f));
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  engine::audio::AudioEngine::SetMusicVolume(0.25f);
  engine::audio::AudioEngine::StopMusic();
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPlaying());

  engine::audio::AudioEngine::Shutdown();
  EXPECT_FALSE(engine::audio::AudioEngine::IsInitialized());
}
