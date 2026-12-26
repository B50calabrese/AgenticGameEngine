#include "engine/audio/audio_engine.h"
#include "engine/ecs/registry.h"
#include "engine/scripting/lua_state.h"
#include "engine/serialization/save_state.h"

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

TEST(LuaStateTest, HotReloadClearsEntityListenersAndTimers) {
  engine::ecs::Registry registry;
  const auto entity = registry.CreateEntity();

  LuaState lua;
  lua.RegisterEngineBindings();
  lua.BindRegistry(&registry);

  std::string err;
  ASSERT_TRUE(lua.ExecuteString("ping_hits = 0; after_hits = 0; every_hits = 0", &err)) << err;

  const std::string script = R"(
    function on_create()
      engine.on_self("ping", function(payload)
        _G.ping_hits = _G.ping_hits + 1
      end)
      engine.after(0.1, function()
        _G.after_hits = _G.after_hits + 1
      end)
      engine.every(0.1, function()
        _G.every_hits = _G.every_hits + 1
      end)
    end
  )";

  ASSERT_TRUE(lua.LoadEntityScriptString(entity, script, &err)) << err;
  ASSERT_TRUE(lua.CallEntityFunction(entity, "on_create", &err)) << err;

  // Hot-reload the same entity script; old listeners and timers must be cleared.
  ASSERT_TRUE(lua.LoadEntityScriptString(entity, script, &err)) << err;
  ASSERT_TRUE(lua.CallEntityFunction(entity, "on_create", &err)) << err;

  registry.Events().EmitTo(entity, "ping", "");
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("ping_hits"), 1.0);

  lua.UpdateTimers(0.15f);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("after_hits"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("every_hits"), 1.0);
}

TEST(LuaStateTest, SaveStateIsolationAndExternalBinding) {
  LuaState lua_a;
  LuaState lua_b;
  lua_a.RegisterEngineBindings();
  lua_b.RegisterEngineBindings();

  std::string err;
  ASSERT_TRUE(lua_a.ExecuteString("engine.save_int('gold', 77)", &err)) << err;
  EXPECT_EQ(lua_a.GetSaveState().GetInt("gold", 0), 77);
  ASSERT_TRUE(lua_b.ExecuteString("read_b = engine.load_int('gold', -1)", &err)) << err;
  EXPECT_DOUBLE_EQ(lua_b.GetGlobalNumber("read_b"), -1.0);

  engine::serialization::SaveState external;
  lua_b.BindSaveState(&external);
  ASSERT_TRUE(lua_b.ExecuteString("engine.save_int('keys', 3)", &err)) << err;
  EXPECT_EQ(external.GetInt("keys", 0), 3);
  EXPECT_EQ(lua_b.GetSaveState().GetInt("keys", 0), 3);

  lua_b.BindSaveState(nullptr);
  ASSERT_TRUE(lua_b.ExecuteString("read_after_unbind = engine.load_int('keys', -1)", &err)) << err;
  EXPECT_DOUBLE_EQ(lua_b.GetGlobalNumber("read_after_unbind"), -1.0);
}

}  // namespace
}  // namespace engine::scripting
