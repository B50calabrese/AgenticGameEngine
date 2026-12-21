#include "engine/ecs/animation_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/renderer/sprites/sprite_animation.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

TEST(SpriteSheetTest, UniformGridAndAxisFlipUVs) {
  engine::renderer::sprites::SpriteAnimation anim;
  anim.frame_count = 4;
  anim.row = 1;
  anim.total_rows = 2;
  anim.current_frame = 2;

  engine::math::Vector2 uv_min;
  engine::math::Vector2 uv_max;
  anim.GetFrameUVs(&uv_min, &uv_max);
  EXPECT_FLOAT_EQ(uv_min.x, 0.50f);
  EXPECT_FLOAT_EQ(uv_min.y, 0.50f);
  EXPECT_FLOAT_EQ(uv_max.x, 0.75f);
  EXPECT_FLOAT_EQ(uv_max.y, 1.00f);

  anim.flip_x = true;
  anim.flip_y = true;
  anim.GetFrameUVs(&uv_min, &uv_max);
  EXPECT_FLOAT_EQ(uv_min.x, 0.75f);
  EXPECT_FLOAT_EQ(uv_max.x, 0.50f);
  EXPECT_FLOAT_EQ(uv_min.y, 1.00f);
  EXPECT_FLOAT_EQ(uv_max.y, 0.50f);
}

TEST(SpriteSheetTest, NonUniformFramesPerFrameDurationAndMultiStepEvents) {
  engine::renderer::sprites::SpriteAnimation anim;
  anim.loop = false;
  anim.fps = 10.0f;  // fallback = 0.1s
  anim.frames = {
      {{0.0f, 0.0f}, {0.2f, 0.5f}, 0.05f, "windup"},
      {{0.2f, 0.0f}, {0.6f, 0.5f}, 0.15f, "hit_active"},
      {{0.6f, 0.0f}, {1.0f, 0.5f}, 0.0f, "recover"},  // uses 1/fps = 0.1s
  };
  EXPECT_EQ(anim.GetEffectiveFrameCount(), 3);

  engine::math::Vector2 uv_min;
  engine::math::Vector2 uv_max;
  anim.GetFrameUVs(&uv_min, &uv_max);
  EXPECT_FLOAT_EQ(uv_min.x, 0.0f);
  EXPECT_FLOAT_EQ(uv_max.x, 0.2f);

  // Advance across frame 0 (0.05s) and frame 1 (0.15s) in a single 0.22s step
  anim.Update(0.22f);
  EXPECT_EQ(anim.current_frame, 2);
  EXPECT_TRUE(anim.frame_changed);
  EXPECT_FALSE(anim.finished);
  ASSERT_EQ(anim.triggered_events.size(), 2u);
  EXPECT_EQ(anim.triggered_events[0], "hit_active");
  EXPECT_EQ(anim.triggered_events[1], "recover");

  // Final step finishes non-looping clip cleanly
  anim.Update(0.10f);
  EXPECT_TRUE(anim.finished);
  EXPECT_TRUE(anim.just_finished);
}

TEST(SpriteSheetTest, AnimationSystemEmitsFrameEventsBeforeFinishAndTransition) {
  engine::ecs::Registry registry;
  const auto entity = registry.CreateEntity();

  std::vector<std::string> log;
  registry.Events().Subscribe(entity, "anim_frame", [&](engine::ecs::EntityEvent& ev) {
    log.push_back("frame:" + ev.payload);
  });
  registry.Events().Subscribe(entity, "anim_finished", [&](engine::ecs::EntityEvent& ev) {
    log.push_back("finish:" + ev.payload);
  });

  auto& sprite = registry.AddComponent<engine::ecs::SpriteComponent>(entity);
  sprite.flip_x = true;
  sprite.pivot = {0.5f, 0.0f};

  engine::renderer::sprites::SpriteAnimation attack;
  attack.loop = false;
  attack.next_clip = "idle";
  attack.frames = {
      {{0.0f, 0.0f}, {0.5f, 1.0f}, 0.10f, "start"},
      {{0.5f, 0.0f}, {1.0f, 1.0f}, 0.10f, "strike"},
  };
  engine::renderer::sprites::SpriteAnimation idle;
  idle.frame_count = 2;
  idle.fps = 4.0f;
  idle.loop = true;

  sprite.clips["attack"] = attack;
  sprite.clips["idle"] = idle;
  ASSERT_TRUE(engine::ecs::AnimationSystem::PlayClip(registry, entity, "attack"));

  engine::ecs::AnimationSystem::Update(registry, 0.11f);
  ASSERT_EQ(log.size(), 1u);
  EXPECT_EQ(log[0], "frame:strike");

  engine::ecs::AnimationSystem::Update(registry, 0.11f);
  ASSERT_EQ(log.size(), 2u);
  EXPECT_EQ(log[1], "finish:attack");
  EXPECT_EQ(engine::ecs::AnimationSystem::GetCurrentClip(registry, entity), "idle");
}
