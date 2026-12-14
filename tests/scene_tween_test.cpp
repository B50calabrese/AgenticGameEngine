#include "engine/core/clock.h"
#include "engine/core/easing.h"
#include "engine/core/scene.h"
#include "engine/core/timer.h"
#include "engine/core/timestep.h"

#include <limits>

#include <gtest/gtest.h>

namespace engine::core {
namespace {

class MockScene : public Scene {
 public:
  void OnEnter() override {
    ++enter_count;
  }
  void OnExit() override {
    ++exit_count;
  }
  void OnPause() override {
    ++pause_count;
  }
  void OnResume() override {
    ++resume_count;
  }
  void OnFixedUpdate(Timestep fixed_dt) override {
    ++fixed_count;
    total_fixed_dt += fixed_dt.GetSeconds();
  }
  void OnUpdate(Timestep dt) override {
    total_dt += dt.GetSeconds();
  }
  void OnRender() override {
    ++render_count;
  }

  int enter_count = 0;
  int exit_count = 0;
  int pause_count = 0;
  int resume_count = 0;
  int fixed_count = 0;
  int render_count = 0;
  float total_fixed_dt = 0.0f;
  float total_dt = 0.0f;
};

TEST(EasingTest, TweenInterpolatesAndFinishes) {
  Tween<float> tween(0.0f, 100.0f, 2.0f, easing::Linear);
  EXPECT_FLOAT_EQ(tween.GetValue(), 0.0f);
  EXPECT_FALSE(tween.IsFinished());

  tween.Update(1.0f);
  EXPECT_FLOAT_EQ(tween.GetValue(), 50.0f);
  EXPECT_FALSE(tween.IsFinished());

  tween.Update(1.5f);
  EXPECT_FLOAT_EQ(tween.GetValue(), 100.0f);
  EXPECT_TRUE(tween.IsFinished());

  tween.Reset();
  EXPECT_FLOAT_EQ(tween.GetValue(), 0.0f);
  EXPECT_FALSE(tween.IsFinished());
}

TEST(SceneManagerTest, TransitionsAndLifecycleHooks) {
  SceneManager manager;
  auto menu = std::make_unique<MockScene>();
  auto game = std::make_unique<MockScene>();
  MockScene* menu_ptr = menu.get();
  MockScene* game_ptr = game.get();

  manager.RegisterScene("menu", std::move(menu));
  manager.RegisterScene("game", std::move(game));

  EXPECT_FALSE(manager.SwitchTo("unknown"));
  EXPECT_TRUE(manager.SwitchTo("menu"));
  EXPECT_EQ(manager.GetCurrentSceneName(), "menu");
  EXPECT_EQ(menu_ptr->enter_count, 1);

  manager.Update(Timestep(0.5f));
  manager.Render();
  EXPECT_FLOAT_EQ(menu_ptr->total_dt, 0.5f);
  EXPECT_EQ(menu_ptr->render_count, 1);

  EXPECT_TRUE(manager.SwitchTo("game"));
  EXPECT_EQ(menu_ptr->exit_count, 1);
  EXPECT_EQ(game_ptr->enter_count, 1);
  EXPECT_EQ(manager.GetCurrentSceneName(), "game");
}

TEST(SceneManagerTest, FixedUpdateAndShutdownLifecycle) {
  SceneManager manager;
  auto game = std::make_unique<MockScene>();
  MockScene* game_ptr = game.get();

  EXPECT_FALSE(manager.HasScene("game"));
  manager.RegisterScene("game", std::move(game));
  EXPECT_TRUE(manager.HasScene("game"));

  ASSERT_TRUE(manager.SwitchTo("game"));
  manager.FixedUpdate(Timestep(1.0f / 60.0f));
  manager.FixedUpdate(Timestep(1.0f / 60.0f));
  EXPECT_EQ(game_ptr->fixed_count, 2);
  EXPECT_NEAR(game_ptr->total_fixed_dt, 2.0f / 60.0f, 1e-5f);

  manager.Shutdown();
  EXPECT_EQ(manager.GetCurrentScene(), nullptr);
  EXPECT_TRUE(manager.GetCurrentSceneName().empty());
  EXPECT_FALSE(manager.HasScene("game"));
}

TEST(FixedTimestepAccumulatorTest, SubStepAccumulationAndInterpolationAlpha) {
  FixedTimestepAccumulator acc;
  acc.fixed_dt = 1.0f / 60.0f;
  acc.max_frame_dt = 0.25f;
  acc.max_steps_per_frame = 8;

  int total_steps = 0;
  float clamped = -1.0f;

  EXPECT_EQ(acc.Advance(0.01f, [&](float) { ++total_steps; }, &clamped), 0);
  EXPECT_FLOAT_EQ(clamped, 0.01f);
  EXPECT_NEAR(acc.GetAlpha(), 0.6f, 1e-4f);

  EXPECT_EQ(acc.Advance(0.01f, [&](float) { ++total_steps; }, &clamped), 1);
  EXPECT_EQ(total_steps, 1);
  EXPECT_NEAR(acc.GetAlpha(), 0.2f, 1e-4f);

  acc.Reset();
  EXPECT_FLOAT_EQ(acc.accumulator, 0.0f);
  EXPECT_FLOAT_EQ(acc.GetAlpha(), 0.0f);
}

TEST(FixedTimestepAccumulatorTest, ZeroNegativeNaNAndHitchClamping) {
  FixedTimestepAccumulator acc;
  acc.fixed_dt = 0.02f;
  acc.max_frame_dt = 0.25f;
  acc.max_steps_per_frame = 5;

  float clamped = -1.0f;
  int steps = 0;
  auto step_fn = [&](float) { ++steps; };

  EXPECT_EQ(acc.Advance(0.0f, step_fn, &clamped), 0);
  EXPECT_FLOAT_EQ(clamped, 0.0f);

  EXPECT_EQ(acc.Advance(-0.5f, step_fn, &clamped), 0);
  EXPECT_FLOAT_EQ(clamped, 0.0f);

  EXPECT_EQ(acc.Advance(std::numeric_limits<float>::quiet_NaN(), step_fn, &clamped), 0);
  EXPECT_FLOAT_EQ(clamped, 0.0f);

  EXPECT_EQ(acc.Advance(std::numeric_limits<float>::infinity(), step_fn, &clamped), 0);
  EXPECT_FLOAT_EQ(clamped, 0.0f);

  // Large 5.0s hitch clamps to max_frame_dt (0.25s), hits 5-step cap, and discards stale debt.
  steps = 0;
  EXPECT_EQ(acc.Advance(5.0f, step_fn, &clamped), 5);
  EXPECT_FLOAT_EQ(clamped, 0.25f);
  EXPECT_EQ(steps, 5);
  EXPECT_LT(acc.accumulator, acc.fixed_dt);
}

TEST(FixedTimestepAccumulatorTest, DisabledWhenFixedDtNonPositive) {
  FixedTimestepAccumulator acc;
  acc.fixed_dt = 0.0f;
  acc.max_frame_dt = 0.25f;

  int steps = 0;
  float clamped = 0.0f;
  EXPECT_EQ(acc.Advance(0.5f, [&](float) { ++steps; }, &clamped), 0);
  EXPECT_EQ(steps, 0);
  EXPECT_FLOAT_EQ(clamped, 0.25f);
  EXPECT_FLOAT_EQ(acc.GetAlpha(), 0.0f);

  Clock clock;
  EXPECT_GE(clock.Tick().GetSeconds(), 0.0f);
  EXPECT_GE(clock.GetTotalElapsedSeconds(), 0.0f);
}

TEST(SceneManagerTest, PushPopOverlayPauseResumeAndSwitchToClearsStack) {
  SceneManager manager;
  auto base = std::make_unique<MockScene>();
  auto pause_overlay = std::make_unique<MockScene>();
  auto modal = std::make_unique<MockScene>();
  MockScene* base_ptr = base.get();
  MockScene* pause_ptr = pause_overlay.get();
  MockScene* modal_ptr = modal.get();

  manager.RegisterScene("base", std::move(base));
  manager.RegisterScene("pause", std::move(pause_overlay));
  manager.RegisterScene("modal", std::move(modal));

  ASSERT_TRUE(manager.PushScene("base"));
  EXPECT_EQ(manager.GetStackDepth(), 1u);
  EXPECT_EQ(base_ptr->enter_count, 1);

  // Pushing duplicate active scene fails safely.
  EXPECT_FALSE(manager.PushScene("base"));

  ASSERT_TRUE(manager.PushScene("pause", {/*render_below=*/true, /*update_below=*/false}));
  EXPECT_EQ(manager.GetStackDepth(), 2u);
  EXPECT_EQ(base_ptr->pause_count, 1);
  EXPECT_EQ(pause_ptr->enter_count, 1);
  EXPECT_EQ(manager.GetCurrentSceneName(), "pause");

  manager.Update(Timestep(0.25f));
  manager.Render();
  EXPECT_FLOAT_EQ(base_ptr->total_dt, 0.0f);
  EXPECT_FLOAT_EQ(pause_ptr->total_dt, 0.25f);
  EXPECT_EQ(base_ptr->render_count, 1);
  EXPECT_EQ(pause_ptr->render_count, 1);

  ASSERT_TRUE(manager.PopScene());
  EXPECT_EQ(manager.GetStackDepth(), 1u);
  EXPECT_EQ(pause_ptr->exit_count, 1);
  EXPECT_EQ(base_ptr->resume_count, 1);
  EXPECT_EQ(manager.GetCurrentSceneName(), "base");

  // Push two scenes and SwitchTo clears the entire stack top-to-bottom.
  ASSERT_TRUE(manager.PushScene("pause"));
  EXPECT_TRUE(manager.SwitchTo("modal"));
  EXPECT_EQ(manager.GetStackDepth(), 1u);
  EXPECT_EQ(pause_ptr->exit_count, 2);
  EXPECT_EQ(base_ptr->exit_count, 1);
  EXPECT_EQ(modal_ptr->enter_count, 1);
  EXPECT_EQ(manager.GetCurrentSceneName(), "modal");
}

TEST(TimerManagerTest, OneShotRepeatingCancelAndReentrancy) {
  TimerManager timers;
  int one_shot_count = 0;
  int repeat_count = 0;
  TimerHandle dynamic_h = kInvalidTimer;
  int dynamic_fired = 0;

  const TimerHandle h_after = timers.After(0.5f, [&]() {
    ++one_shot_count;
    dynamic_h = timers.After(0.25f, [&]() { ++dynamic_fired; });
  });
  EXPECT_NE(h_after, kInvalidTimer);
  EXPECT_TRUE(timers.IsActive(h_after));

  const TimerHandle h_every = timers.Every(0.3f, [&]() { ++repeat_count; });
  const TimerHandle h_cancel = timers.Every(0.2f, [&]() { FAIL() << "Cancelled timer fired"; });
  EXPECT_TRUE(timers.Cancel(h_cancel));
  EXPECT_FALSE(timers.IsActive(h_cancel));

  // Invalid repeating interval rejected safely.
  EXPECT_EQ(timers.Every(0.0f, [&]() {}), kInvalidTimer);

  timers.Update(0.5f);
  EXPECT_EQ(one_shot_count, 1);
  EXPECT_FALSE(timers.IsActive(h_after));
  EXPECT_EQ(repeat_count, 1);
  EXPECT_TRUE(timers.IsActive(dynamic_h));

  timers.Update(0.25f);
  EXPECT_EQ(dynamic_fired, 1);
  EXPECT_EQ(repeat_count, 2);

  EXPECT_TRUE(timers.Cancel(h_every));
  EXPECT_EQ(timers.GetActiveCount(), 0u);
}

}  // namespace
}  // namespace engine::core
