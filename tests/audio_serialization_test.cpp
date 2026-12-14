#include "engine/audio/audio_engine.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/camera_2d.h"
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

TEST(AudioEngineTest, PreDecodedDeduplicationOverlappingPlaybackAndShutdown) {
  ASSERT_TRUE(engine::audio::AudioEngine::Initialize());
  EXPECT_EQ(engine::audio::AudioEngine::GetActiveVoiceCount(), 0u);

  const auto sfx1 = engine::audio::AudioEngine::LoadSound("sfx/predecode_test_click.wav");
  const auto sfx2 = engine::audio::AudioEngine::LoadSound("sfx/predecode_test_click.wav");
  ASSERT_TRUE(sfx1.IsValid());
  EXPECT_EQ(sfx1.id, sfx2.id);

  const auto empty = engine::audio::AudioEngine::LoadSound("");
  EXPECT_FALSE(empty.IsValid());

  // Safe no-op on invalid handle
  engine::audio::AudioEngine::PlaySfx(engine::audio::SoundHandle{0}, 1.0f, 1.0f);
  engine::audio::AudioEngine::PlaySfx(engine::audio::SoundHandle{99999}, 1.0f, 1.0f);
  EXPECT_EQ(engine::audio::AudioEngine::GetActiveVoiceCount(), 0u);

  // Overlapping playback reuses pre-decoded voice pool cleanly
  engine::audio::AudioEngine::SetMasterVolume(0.0f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMasterVolume(), 0.0f);

  for (int i = 0; i < 4; ++i) {
    engine::audio::AudioEngine::PlaySfx(sfx1, 2.5f, 0.1f + static_cast<float>(i));
  }
  const std::size_t active_four = engine::audio::AudioEngine::GetActiveVoiceCount();
  EXPECT_GE(active_four, 1u);
  EXPECT_LE(active_four, 4u);

  // Stress overlapping beyond pool size (8) to exercise round-robin voice stealing
  for (int i = 0; i < 12; ++i) {
    engine::audio::AudioEngine::PlaySfx(sfx1, 0.5f, 1.0f);
  }
  EXPECT_LE(engine::audio::AudioEngine::GetActiveVoiceCount(), 8u);

  engine::audio::AudioEngine::Shutdown();
  EXPECT_FALSE(engine::audio::AudioEngine::IsInitialized());
  EXPECT_EQ(engine::audio::AudioEngine::GetActiveVoiceCount(), 0u);

  // Post-shutdown PlaySfx must be a safe no-op
  engine::audio::AudioEngine::PlaySfx(sfx1, 1.0f, 1.0f);
}

TEST(AudioEngineTest, BusesPauseResumeAndSpatialPanning) {
  ASSERT_TRUE(engine::audio::AudioEngine::Initialize());

  engine::audio::AudioEngine::SetSfxVolume(0.6f);
  engine::audio::AudioEngine::SetMusicVolume(0.4f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetSfxVolume(), 0.6f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMusicVolume(), 0.4f);

  // Clamp bus volumes safely
  engine::audio::AudioEngine::SetSfxVolume(5.0f);
  engine::audio::AudioEngine::SetMusicVolume(-1.0f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetSfxVolume(), 2.0f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMusicVolume(), 0.0f);

  EXPECT_TRUE(engine::audio::AudioEngine::PlayMusic("music/bus_test.ogg", true, 0.5f));
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPaused());

  engine::audio::AudioEngine::PauseMusic();
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPaused());

  engine::audio::AudioEngine::ResumeMusic();
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPaused());

  // Spatial params & listener tracking
  engine::audio::AudioEngine::SetListenerPosition(100.0f, 50.0f);
  float lx = 0.0f;
  float ly = 0.0f;
  engine::audio::AudioEngine::GetListenerPosition(&lx, &ly);
  EXPECT_FLOAT_EQ(lx, 100.0f);
  EXPECT_FLOAT_EQ(ly, 50.0f);

  const auto center =
      engine::audio::AudioEngine::ComputeSpatialAudioParams(100.0f, 50.0f, lx, ly, 400.0f);
  EXPECT_FLOAT_EQ(center.volume_scale, 1.0f);
  EXPECT_FLOAT_EQ(center.pan, 0.0f);

  const auto right =
      engine::audio::AudioEngine::ComputeSpatialAudioParams(300.0f, 50.0f, lx, ly, 400.0f);
  EXPECT_NEAR(right.volume_scale, 0.5f, 1e-4f);
  EXPECT_NEAR(right.pan, 0.5f, 1e-4f);

  const auto far_left =
      engine::audio::AudioEngine::ComputeSpatialAudioParams(-500.0f, 50.0f, lx, ly, 400.0f);
  EXPECT_FLOAT_EQ(far_left.volume_scale, 0.0f);
  EXPECT_FLOAT_EQ(far_left.pan, -1.0f);

  const auto sfx = engine::audio::AudioEngine::LoadSound("sfx/spatial_test.wav");
  ASSERT_TRUE(sfx.IsValid());
  // Out-of-range spatial sound is culled cleanly without consuming active voices
  engine::audio::AudioEngine::PlaySfxAt(sfx, 900.0f, 50.0f, 400.0f);
  EXPECT_EQ(engine::audio::AudioEngine::GetActiveVoiceCount(), 0u);

  // In-range spatial sound activates a voice, PauseAll stops & ResumeAll resumes
  engine::audio::AudioEngine::PlaySfxAt(sfx, 150.0f, 50.0f, 400.0f, 1.0f, 1.0f);
  EXPECT_GE(engine::audio::AudioEngine::GetActiveVoiceCount(), 1u);

  engine::audio::AudioEngine::PauseAll();
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_EQ(engine::audio::AudioEngine::GetActiveVoiceCount(), 0u);

  engine::audio::AudioEngine::ResumeAll();
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_GE(engine::audio::AudioEngine::GetActiveVoiceCount(), 1u);

  engine::audio::AudioEngine::Shutdown();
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

TEST(SerializationTest, SceneSerializerRoundTripsTilemapMultiClipSpritesAndHierarchy) {
  const auto tmp_path =
      (std::filesystem::temp_directory_path() / "age_full_roundtrip.scene").string();

  engine::ecs::Registry src;
  const auto world_root = src.CreateEntity();
  src.AddComponent<engine::ecs::TagComponent>(world_root, "WorldRoot");
  src.AddComponent<engine::ecs::Transform2DComponent>(world_root,
                                                      engine::math::Vector2(100.0f, 50.0f));

  const auto map_ent = src.CreateEntity();
  src.AddComponent<engine::ecs::TagComponent>(map_ent, "LevelMap");
  src.AddComponent<engine::ecs::Transform2DComponent>(map_ent, engine::math::Vector2(16.0f, 8.0f));
  ASSERT_TRUE(engine::ecs::Hierarchy::SetParent(src, map_ent, world_root));

  auto& tm = src.AddComponent<engine::ecs::TilemapComponent>(map_ent);
  tm.offset = {4.0f, 2.0f};
  tm.visible = true;
  tm.collider_layer = 0x4u;
  tm.collider_mask = 0x3u;
  tm.map.tile_size = 16.0f;
  tm.map.tileset_columns = 4;
  tm.map.tileset_rows = 2;
  tm.map.Resize(3, 2, -1);
  tm.map.solid_tiles.insert(1);
  tm.map.tile_flags[1] = engine::renderer::TileFlagBits::kSolid;
  tm.map.tile_flags[2] = engine::renderer::TileFlagBits::kTrigger;
  tm.map.tile_colors[1] = engine::renderer::Color(0.5f, 0.25f, 0.75f, 1.0f);
  const std::size_t ground = tm.map.AddLayer("ground", 0.0f, true);
  tm.map.SetLayerTile(ground, 0, 0, 1);
  tm.map.SetLayerTile(ground, 1, 0, 1);
  const std::size_t triggers = tm.map.AddLayer("triggers", 1.0f, true);
  tm.map.SetLayerTile(triggers, 2, 1, 2);
  engine::ecs::TransformHierarchySystem::Update(src);
  ASSERT_EQ(engine::ecs::TilemapSystem::SyncAllDirtyColliders(src), 2u);

  const auto hero = src.CreateEntity();
  src.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
  src.AddComponent<engine::ecs::Transform2DComponent>(hero, engine::math::Vector2(24.0f, 32.0f));
  ASSERT_TRUE(engine::ecs::Hierarchy::SetParent(src, hero, world_root));
  auto& bc = src.AddComponent<engine::ecs::BoxCollider2DComponent>(hero);
  bc.layer = 0x8u;
  bc.mask = 0x6u;

  auto& sp = src.AddComponent<engine::ecs::SpriteComponent>(hero);
  sp.flip_x = true;
  sp.flip_y = false;
  sp.pivot = {0.25f, 0.0f};
  sp.current_clip = "attack";
  engine::renderer::SpriteAnimation attack;
  attack.loop = false;
  attack.next_clip = "idle";
  attack.flip_x = true;
  attack.frames = {
      {{0.0f, 0.0f}, {0.5f, 1.0f}, 0.08f, "slash"},
      {{0.5f, 0.0f}, {1.0f, 1.0f}, 0.12f, ""},
  };
  sp.clips["attack"] = attack;
  sp.animation = attack;

  const auto cam_ent = src.CreateEntity();
  src.AddComponent<engine::ecs::TagComponent>(cam_ent, "MainCam");
  auto& cam = src.AddComponent<engine::renderer::Camera2DComponent>(cam_ent);
  cam.position = {320.0f, 180.0f};
  cam.zoom = 1.5f;
  cam.target = hero;
  cam.clamp_to_bounds = true;
  cam.bounds_max = {1920.0f, 1080.0f};
  cam.follow_smoothing = 6.5f;

  ASSERT_TRUE(engine::serialization::SceneSerializer::Save(tmp_path, src));

  engine::ecs::Registry dst;
  ASSERT_TRUE(engine::serialization::SceneSerializer::Load(tmp_path, dst));

  // Locate restored named entities (baked colliders were excluded on Save)
  engine::ecs::EntityId dst_root = engine::ecs::kNullEntity;
  engine::ecs::EntityId dst_map = engine::ecs::kNullEntity;
  engine::ecs::EntityId dst_hero = engine::ecs::kNullEntity;
  engine::ecs::EntityId dst_cam = engine::ecs::kNullEntity;
  int tagged_count = 0;
  dst.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        ++tagged_count;
        if (tag.tag == "WorldRoot") {
          dst_root = eid;
        } else if (tag.tag == "LevelMap") {
          dst_map = eid;
        } else if (tag.tag == "Hero") {
          dst_hero = eid;
        } else if (tag.tag == "MainCam") {
          dst_cam = eid;
        }
      });
  EXPECT_EQ(tagged_count, 4);
  ASSERT_NE(dst_root, engine::ecs::kNullEntity);
  ASSERT_NE(dst_map, engine::ecs::kNullEntity);
  ASSERT_NE(dst_hero, engine::ecs::kNullEntity);
  ASSERT_NE(dst_cam, engine::ecs::kNullEntity);

  EXPECT_EQ(engine::ecs::Hierarchy::GetParent(dst, dst_map), dst_root);
  EXPECT_EQ(engine::ecs::Hierarchy::GetParent(dst, dst_hero), dst_root);
  const auto root_children = engine::ecs::Hierarchy::GetChildren(dst, dst_root);
  ASSERT_EQ(root_children.size(), 2u);
  EXPECT_EQ(root_children[0], dst_map);
  EXPECT_EQ(root_children[1], dst_hero);

  const auto& dst_cam_comp = dst.GetComponent<engine::renderer::Camera2DComponent>(dst_cam);
  EXPECT_FLOAT_EQ(dst_cam_comp.position.x, 320.0f);
  EXPECT_FLOAT_EQ(dst_cam_comp.zoom, 1.5f);
  EXPECT_EQ(dst_cam_comp.target, dst_hero);
  EXPECT_TRUE(dst_cam_comp.clamp_to_bounds);
  EXPECT_FLOAT_EQ(dst_cam_comp.bounds_max.x, 1920.0f);
  EXPECT_FLOAT_EQ(dst_cam_comp.follow_smoothing, 6.5f);
  const auto& hero_world = dst.GetComponent<engine::ecs::WorldTransform2DComponent>(dst_hero);
  EXPECT_FLOAT_EQ(hero_world.position.x, 124.0f);
  EXPECT_FLOAT_EQ(hero_world.position.y, 82.0f);

  const auto& dst_sp = dst.GetComponent<engine::ecs::SpriteComponent>(dst_hero);
  EXPECT_TRUE(dst_sp.flip_x);
  EXPECT_FLOAT_EQ(dst_sp.pivot.x, 0.25f);
  EXPECT_FLOAT_EQ(dst_sp.pivot.y, 0.0f);
  EXPECT_EQ(dst_sp.current_clip, "attack");
  ASSERT_EQ(dst_sp.clips.count("attack"), 1u);
  const auto& restored_attack = dst_sp.clips.at("attack");
  EXPECT_FALSE(restored_attack.loop);
  EXPECT_EQ(restored_attack.next_clip, "idle");
  EXPECT_TRUE(restored_attack.flip_x);
  ASSERT_EQ(restored_attack.frames.size(), 2u);
  EXPECT_EQ(restored_attack.frames[0].event_name, "slash");
  EXPECT_FLOAT_EQ(restored_attack.frames[0].duration, 0.08f);

  const auto& dst_bc = dst.GetComponent<engine::ecs::BoxCollider2DComponent>(dst_hero);
  EXPECT_EQ(dst_bc.layer, 0x8u);
  EXPECT_EQ(dst_bc.mask, 0x6u);

  // Round-trip CircleCollider2DComponent as well
  engine::ecs::Registry circle_src;
  auto ball = circle_src.CreateEntity();
  circle_src.AddComponent<engine::ecs::TagComponent>(ball, "Ball");
  auto& src_cc = circle_src.AddComponent<engine::ecs::CircleCollider2DComponent>(ball);
  src_cc.radius = 24.5f;
  src_cc.offset = {2.0f, -3.0f};
  src_cc.is_trigger = true;
  src_cc.layer = 0x10u;
  src_cc.mask = 0x20u;
  const auto cc_path =
      (std::filesystem::temp_directory_path() / "age_circle_roundtrip.scene").string();
  ASSERT_TRUE(engine::serialization::SceneSerializer::Save(cc_path, circle_src));
  engine::ecs::Registry circle_dst;
  engine::ecs::EntityId ball_dst = engine::ecs::kNullEntity;
  ASSERT_TRUE(engine::serialization::SceneSerializer::Load(cc_path, circle_dst, &ball_dst));
  ASSERT_TRUE(circle_dst.HasComponent<engine::ecs::CircleCollider2DComponent>(ball_dst));
  const auto& dst_cc = circle_dst.GetComponent<engine::ecs::CircleCollider2DComponent>(ball_dst);
  EXPECT_FLOAT_EQ(dst_cc.radius, 24.5f);
  EXPECT_FLOAT_EQ(dst_cc.offset.x, 2.0f);
  EXPECT_FLOAT_EQ(dst_cc.offset.y, -3.0f);
  EXPECT_TRUE(dst_cc.is_trigger);
  EXPECT_EQ(dst_cc.layer, 0x10u);
  EXPECT_EQ(dst_cc.mask, 0x20u);
  std::filesystem::remove(cc_path);

  const auto& dst_tm = dst.GetComponent<engine::ecs::TilemapComponent>(dst_map);
  EXPECT_FLOAT_EQ(dst_tm.offset.x, 4.0f);
  EXPECT_EQ(dst_tm.collider_layer, 0x4u);
  EXPECT_EQ(dst_tm.collider_mask, 0x3u);
  ASSERT_EQ(dst_tm.map.layers.size(), 2u);
  EXPECT_EQ(dst_tm.map.GetLayerTile(0, 0, 0), 1);
  EXPECT_EQ(dst_tm.map.GetLayerTile(1, 2, 1), 2);
  // Colliders remain deferred until explicit sync so Load avoids eager entity spawns.
  EXPECT_TRUE(dst_tm.colliders_dirty);
  EXPECT_TRUE(dst_tm.baked_collider_entities.empty());

  ASSERT_EQ(engine::ecs::TilemapSystem::SyncAllDirtyColliders(dst), 2u);
  ASSERT_EQ(dst_tm.baked_collider_entities.size(), 2u);
  const auto& baked0_tf =
      dst.GetComponent<engine::ecs::Transform2DComponent>(dst_tm.baked_collider_entities[0]);
  EXPECT_FLOAT_EQ(baked0_tf.position.x, 120.0f);
  EXPECT_FLOAT_EQ(baked0_tf.position.y, 60.0f);
  EXPECT_FALSE(dst_tm.colliders_dirty);

  std::filesystem::remove(tmp_path);
}

TEST(SerializationTest, SceneSerializerHandlesMalformedSceneInputsSafely) {
  const auto tmp_path = (std::filesystem::temp_directory_path() / "age_malformed.scene").string();
  engine::serialization::SaveState malformed;
  malformed.SetInt("count", 2);

  // e0: self-parent cycle attempt in cycle with e1, bad clip_count, bad tilemap dimensions
  malformed.SetString("e0.tag", "CyclicA\nInjectedLine");
  malformed.SetInt("e0.parent", 1);
  malformed.SetBool("e0.has_sp", true);
  malformed.SetInt("e0.clip_count", -5);
  malformed.SetBool("e0.has_tm", true);
  malformed.SetInt("e0.tm.w", -3);
  malformed.SetInt("e0.tm.h", 2);
  malformed.SetString("e0.tm.tiles", "1,2,3");

  // e1: points back to e0 (cycle) + out-of-range camera target
  malformed.SetString("e1.tag", "CyclicB");
  malformed.SetInt("e1.parent", 0);
  malformed.SetBool("e1.has_cam", true);
  malformed.SetInt("e1.cam.target", 42);
  ASSERT_TRUE(malformed.SaveToFile(tmp_path));

  engine::ecs::Registry dst;
  engine::ecs::EntityId e0 = engine::ecs::kNullEntity;
  ASSERT_TRUE(engine::serialization::SceneSerializer::Load(tmp_path, dst, &e0));
  ASSERT_NE(e0, engine::ecs::kNullEntity);

  // Linebreak in SetString was sanitized so file parsed cleanly with 2 entities
  EXPECT_EQ(dst.GetComponent<engine::ecs::TagComponent>(e0).tag, "CyclicA InjectedLine");

  // Hierarchy must contain zero cycles (at least one entity stays root)
  engine::ecs::EntityId e1 = engine::ecs::kNullEntity;
  dst.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        if (tag.tag == "CyclicB") {
          e1 = eid;
        }
      });
  ASSERT_NE(e1, engine::ecs::kNullEntity);
  EXPECT_FALSE(engine::ecs::Hierarchy::GetParent(dst, e0) == e1 &&
               engine::ecs::Hierarchy::GetParent(dst, e1) == e0);

  // Out-of-range camera target resolves safely to kNullEntity
  EXPECT_EQ(dst.GetComponent<engine::renderer::Camera2DComponent>(e1).target,
            engine::ecs::kNullEntity);

  // Negative tilemap dimension clamped to 0 cleanly
  const auto& tm = dst.GetComponent<engine::ecs::TilemapComponent>(e0);
  EXPECT_EQ(tm.map.width, 0);
  EXPECT_TRUE(tm.colliders_dirty);

  std::filesystem::remove(tmp_path);
}

TEST(SerializationTest, SceneSerializerLoadsLegacyFormatWithSensibleDefaults) {
  const auto tmp_path = (std::filesystem::temp_directory_path() / "age_legacy.scene").string();
  engine::serialization::SaveState legacy;
  legacy.SetInt("count", 1);
  legacy.SetString("e0.tag", "LegacyHero");
  legacy.SetBool("e0.has_sp", true);
  legacy.SetFloat("e0.sw", 40.0f);
  legacy.SetFloat("e0.sh", 40.0f);
  legacy.SetInt("e0.af", 4);
  legacy.SetFloat("e0.afps", 10.0f);
  legacy.SetBool("e0.has_bc", true);
  legacy.SetFloat("e0.cw", 20.0f);
  legacy.SetFloat("e0.ch", 20.0f);
  ASSERT_TRUE(legacy.SaveToFile(tmp_path));

  engine::ecs::Registry dst;
  engine::ecs::EntityId first = engine::ecs::kNullEntity;
  ASSERT_TRUE(engine::serialization::SceneSerializer::Load(tmp_path, dst, &first));
  ASSERT_NE(first, engine::ecs::kNullEntity);
  const auto& sp = dst.GetComponent<engine::ecs::SpriteComponent>(first);
  EXPECT_FALSE(sp.flip_x);
  EXPECT_FLOAT_EQ(sp.pivot.x, 0.5f);
  EXPECT_EQ(sp.animation.frame_count, 4);
  EXPECT_FLOAT_EQ(sp.animation.fps, 10.0f);
  const auto& bc = dst.GetComponent<engine::ecs::BoxCollider2DComponent>(first);
  EXPECT_EQ(bc.layer, 0x00000001u);
  EXPECT_EQ(bc.mask, 0xFFFFFFFFu);

  std::filesystem::remove(tmp_path);
}

}  // namespace
