#include "engine/audio/audio_engine.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/serialization/project_manifest.h"
#include "engine/serialization/save_state.h"
#include "engine/serialization/scene_serializer.h"

#include <filesystem>

#include <gtest/gtest.h>

namespace {

TEST(AudioEngineTest, InitializeLoadAndMusicLifecycle) {
  EXPECT_TRUE(engine::audio::AudioEngine::Initialize());
  EXPECT_TRUE(engine::audio::AudioEngine::IsInitialized());

  engine::audio::AudioEngine::SetMasterVolume(0.75f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMasterVolume(), 0.75f);

  auto sfx = engine::audio::AudioEngine::LoadSound("sfx/click.wav");
  EXPECT_TRUE(sfx.IsValid());
  engine::audio::AudioEngine::PlaySfx(sfx, 0.8f);

  EXPECT_TRUE(engine::audio::AudioEngine::PlayMusic("music/theme.ogg"));
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  engine::audio::AudioEngine::StopMusic();
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPlaying());

  engine::audio::AudioEngine::Shutdown();
  EXPECT_FALSE(engine::audio::AudioEngine::IsInitialized());
}

TEST(SaveStateTest, RoundTripStringSerialization) {
  engine::serialization::SaveState save;
  save.SetInt("gold", 250);
  save.SetFloat("volume", 0.6f);
  save.SetBool("muted", false);
  save.SetString("hero", "Ironclad");

  const std::string serialized = save.SerializeToString();

  engine::serialization::SaveState loaded;
  EXPECT_TRUE(loaded.DeserializeFromString(serialized));
  EXPECT_EQ(loaded.GetInt("gold"), 250);
  EXPECT_NEAR(loaded.GetFloat("volume"), 0.6f, 0.001f);
  EXPECT_FALSE(loaded.GetBool("muted"));
  EXPECT_EQ(loaded.GetString("hero"), "Ironclad");
}

TEST(ProjectManifestTest, SaveAndLoadRoundTrip) {
  engine::serialization::ProjectManifest m;
  m.name = "Test Game";
  m.start_scene = "scenes/title.scene";
  m.scenes = {"scenes/title.scene", "scenes/level1.scene"};
  ASSERT_TRUE(m.SaveToFile("/tmp/age_test_project.age"));

  engine::serialization::ProjectManifest loaded;
  ASSERT_TRUE(loaded.LoadFromFile("/tmp/age_test_project.age"));
  EXPECT_EQ(loaded.name, "Test Game");
  EXPECT_EQ(loaded.start_scene, "scenes/title.scene");
  ASSERT_EQ(loaded.scenes.size(), 2u);
  EXPECT_EQ(loaded.scenes[1], "scenes/level1.scene");
}

TEST(SceneSerializerTest, RoundTripAllComponents) {
  const auto tmp_path =
      (std::filesystem::temp_directory_path() / "age_scene_serializer_test.scene").string();
  std::filesystem::remove(tmp_path);

  engine::ecs::Registry src;
  const auto e = src.CreateEntity();
  src.AddComponent<engine::ecs::TagComponent>(e, "Player");
  src.AddComponent<engine::ecs::Transform2DComponent>(e, engine::math::Vector2(12.5f, -34.0f),
                                                      engine::math::Vector2(2.0f, 1.5f), 0.75f);
  auto& sp = src.AddComponent<engine::ecs::SpriteComponent>(
      e, engine::math::Vector2(48.0f, 64.0f), engine::renderer::Color(0.2f, 0.4f, 0.6f, 0.8f));
  sp.animation.frame_count = 6;
  sp.animation.fps = 12.0f;
  src.AddComponent<engine::ecs::ScriptComponent>(e, "scripts/hero.lua");
  src.AddComponent<engine::ecs::AudioSourceComponent>(e, "sfx/jump.wav", 0.7f, true, true);
  src.AddComponent<engine::ecs::RigidBody2DComponent>(e, engine::math::Vector2(10.0f, -20.0f), 1.5f,
                                                      0.2f, true);
  src.AddComponent<engine::ecs::BoxCollider2DComponent>(e, engine::math::Vector2(30.0f, 40.0f),
                                                        engine::math::Vector2(2.0f, 4.0f), true);
  src.AddComponent<engine::ecs::HealthComponent>(e, 75.0f, 120.0f);

  ASSERT_TRUE(engine::serialization::SceneSerializer::Save(tmp_path, src));

  engine::ecs::Registry dst;
  engine::ecs::EntityId first = engine::ecs::kNullEntity;
  ASSERT_TRUE(engine::serialization::SceneSerializer::Load(tmp_path, dst, &first));
  ASSERT_NE(first, engine::ecs::kNullEntity);
  EXPECT_TRUE(dst.IsAlive(first));

  EXPECT_EQ(dst.GetComponent<engine::ecs::TagComponent>(first).tag, "Player");
  const auto& tf = dst.GetComponent<engine::ecs::Transform2DComponent>(first);
  EXPECT_FLOAT_EQ(tf.position.x, 12.5f);
  EXPECT_FLOAT_EQ(tf.position.y, -34.0f);
  EXPECT_FLOAT_EQ(tf.scale.x, 2.0f);
  EXPECT_FLOAT_EQ(tf.rotation_radians, 0.75f);

  const auto& dsp = dst.GetComponent<engine::ecs::SpriteComponent>(first);
  EXPECT_FLOAT_EQ(dsp.size.x, 48.0f);
  EXPECT_FLOAT_EQ(dsp.color.b, 0.6f);
  EXPECT_EQ(dsp.animation.frame_count, 6);
  EXPECT_FLOAT_EQ(dsp.animation.fps, 12.0f);

  EXPECT_EQ(dst.GetComponent<engine::ecs::ScriptComponent>(first).script_path, "scripts/hero.lua");
  const auto& au = dst.GetComponent<engine::ecs::AudioSourceComponent>(first);
  EXPECT_EQ(au.sound_path, "sfx/jump.wav");
  EXPECT_FLOAT_EQ(au.volume, 0.7f);
  EXPECT_TRUE(au.loop);
  EXPECT_TRUE(au.play_on_start);

  const auto& rb = dst.GetComponent<engine::ecs::RigidBody2DComponent>(first);
  EXPECT_FLOAT_EQ(rb.velocity.x, 10.0f);
  EXPECT_FLOAT_EQ(rb.gravity_scale, 1.5f);
  EXPECT_TRUE(rb.is_kinematic);

  const auto& bc = dst.GetComponent<engine::ecs::BoxCollider2DComponent>(first);
  EXPECT_FLOAT_EQ(bc.size.x, 30.0f);
  EXPECT_FLOAT_EQ(bc.offset.y, 4.0f);
  EXPECT_TRUE(bc.is_trigger);

  const auto& hp = dst.GetComponent<engine::ecs::HealthComponent>(first);
  EXPECT_FLOAT_EQ(hp.hp, 75.0f);
  EXPECT_FLOAT_EQ(hp.max_hp, 120.0f);

  std::filesystem::remove(tmp_path);
}

}  // namespace
