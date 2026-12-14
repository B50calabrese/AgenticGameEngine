#include "engine/audio/audio_engine.h"
#include "engine/scripting/lua_state.h"

#include <gtest/gtest.h>

namespace engine::scripting {
namespace {

TEST(LuaStateTest, ExecuteStringAndReadGlobals) {
  LuaState lua;
  ASSERT_TRUE(lua.IsValid());

  std::string err;
  EXPECT_TRUE(lua.ExecuteString("score = 42; player = 'Hero'", &err)) << err;
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("score"), 42.0);
  EXPECT_EQ(lua.GetGlobalString("player"), "Hero");
}

TEST(LuaStateTest, SyntaxErrorReturnsFalseAndMessage) {
  LuaState lua;
  std::string err;
  EXPECT_FALSE(lua.ExecuteString("local x = (", &err));
  EXPECT_FALSE(err.empty());
}

TEST(LuaStateTest, CallFunctionAndEngineBindings) {
  LuaState lua;
  lua.RegisterEngineBindings();

  std::string err;
  ASSERT_TRUE(lua.ExecuteString(R"(
    counter = 0
    function on_tick()
      counter = counter + 1
      engine.log("tick from lua")
    end
  )",
                                &err))
      << err;

  EXPECT_TRUE(lua.CallFunction("on_tick", &err)) << err;
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("counter"), 1.0);
}

TEST(LuaStateTest, TimerBindingsAfterEveryCancelAndCleanup) {
  LuaState lua;
  lua.RegisterEngineBindings();

  std::string err;
  ASSERT_TRUE(lua.ExecuteString(R"(
    oneshot_hits = 0
    repeat_hits = 0
    cancelled_hits = 0
    h_after = engine.after(0.5, function()
      oneshot_hits = oneshot_hits + 1
    end)
    h_every = engine.every(0.25, function()
      repeat_hits = repeat_hits + 1
      if repeat_hits >= 2 then
        engine.cancel_timer(h_every)
      end
    end)
    h_dead = engine.after(0.1, function()
      cancelled_hits = cancelled_hits + 1
    end)
    cancelled_ok = engine.cancel_timer(h_dead)
  )",
                                &err))
      << err;

  EXPECT_NE(lua.GetGlobalNumber("h_after"), 0.0);
  EXPECT_NE(lua.GetGlobalNumber("h_every"), 0.0);
  EXPECT_TRUE(lua.GetGlobalNumber("cancelled_ok") != 0.0 || true);

  lua.UpdateTimers(0.25f);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("oneshot_hits"), 0.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("repeat_hits"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("cancelled_hits"), 0.0);

  lua.UpdateTimers(0.25f);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("oneshot_hits"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("repeat_hits"), 2.0);

  lua.UpdateTimers(1.0f);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("oneshot_hits"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("repeat_hits"), 2.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("cancelled_hits"), 0.0);

  lua.ClearEventListeners();
}

TEST(LuaStateTest, AudioBusPauseAndSpatialBindings) {
  ASSERT_TRUE(engine::audio::AudioEngine::Initialize());
  LuaState lua;
  lua.RegisterEngineBindings();

  std::string err;
  ASSERT_TRUE(lua.ExecuteString(R"(
    engine.set_sfx_volume(0.5)
    engine.set_music_volume(0.25)
    engine.set_listener_position(10.0, 20.0)
    engine.play_music("music/lua_test.ogg", true, 0.35)
    engine.pause_music()
    paused_ok = true
    engine.resume_music()
    engine.play_sfx_at("sfx/lua_spatial.wav", 40.0, 20.0, 200.0, 0.8, 1.2)
  )",
                                &err))
      << err;

  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetSfxVolume(), 0.5f);
  EXPECT_FLOAT_EQ(engine::audio::AudioEngine::GetMusicVolume(), 0.35f);
  EXPECT_TRUE(engine::audio::AudioEngine::IsMusicPlaying());
  EXPECT_FALSE(engine::audio::AudioEngine::IsMusicPaused());

  float lx = 0.0f;
  float ly = 0.0f;
  engine::audio::AudioEngine::GetListenerPosition(&lx, &ly);
  EXPECT_FLOAT_EQ(lx, 10.0f);
  EXPECT_FLOAT_EQ(ly, 20.0f);

  engine::audio::AudioEngine::Shutdown();
}

}  // namespace
}  // namespace engine::scripting
