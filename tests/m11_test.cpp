#include "engine/assets/asset_manager.h"
#include "engine/core/event_bus.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/input/input.h"
#include "engine/renderer/hal/framebuffer.h"
#include "engine/scripting/lua_state.h"
#include "engine/scripting/script_system.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace {

class DummyTexture2D : public engine::renderer::hal::Texture2D {
 public:
  explicit DummyTexture2D(std::uint32_t id) : id_(id) {}

  const engine::renderer::hal::TextureSpecification& GetSpecification() const override {
    return spec_;
  }
  std::uint32_t GetWidth() const override {
    return 16;
  }
  std::uint32_t GetHeight() const override {
    return 16;
  }
  std::uint32_t GetRendererId() const override {
    return id_;
  }
  const std::string& GetPath() const override {
    return path_;
  }
  void SetData(const void*, std::uint32_t) override {}
  void Bind(std::uint32_t) const override {}
  bool IsLoaded() const override {
    return true;
  }
  bool operator==(const Texture2D& other) const override {
    return id_ == other.GetRendererId();
  }

 private:
  engine::renderer::hal::TextureSpecification spec_;
  std::string path_ = "dummy";
  std::uint32_t id_ = 0;
};

}  // namespace

TEST(EventBusTest, SubscribeEmitAndUnsubscribe) {
  engine::core::EventBus bus;
  std::vector<std::string> received;

  const auto id = bus.Subscribe("score_changed",
                                [&](const std::string& payload) { received.push_back(payload); });
  EXPECT_EQ(bus.ListenerCount("score_changed"), 1u);

  bus.Emit("score_changed", "+100");
  bus.Emit("score_changed", "+250");
  ASSERT_EQ(received.size(), 2u);
  EXPECT_EQ(received[0], "+100");
  EXPECT_EQ(received[1], "+250");

  bus.Unsubscribe("score_changed", id);
  EXPECT_EQ(bus.ListenerCount("score_changed"), 0u);

  bus.Emit("score_changed", "+500");
  EXPECT_EQ(received.size(), 2u);
}

TEST(LuaEnvIsolationTest, TwoEntitiesDefineOnUpdateWithoutCollision) {
  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();

  const std::string script_a = R"(
    value = 10
    function on_update()
      value = value + 1
    end
  )";

  const std::string script_b = R"(
    value = 100
    function on_update()
      value = value + 5
    end
  )";

  std::string err;
  ASSERT_TRUE(lua.LoadEntityScriptString(1, script_a, &err)) << err;
  ASSERT_TRUE(lua.LoadEntityScriptString(2, script_b, &err)) << err;

  ASSERT_TRUE(lua.CallEntityFunction(1, "on_update", &err)) << err;
  ASSERT_TRUE(lua.CallEntityFunction(1, "on_update", &err)) << err;
  ASSERT_TRUE(lua.CallEntityFunction(2, "on_update", &err)) << err;

  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(1, "value"), 12.0);
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(2, "value"), 105.0);

  lua.DestroyEntityEnv(1);
  EXPECT_FALSE(lua.CallEntityFunction(1, "on_update"));
  EXPECT_TRUE(lua.CallEntityFunction(2, "on_update"));
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(2, "value"), 110.0);
}

TEST(LuaEventBusTest, LuaEmitAndOnInteropAndRaiiCleanup) {
  auto& bus = engine::core::EventBus::Global();
  bus.Clear();

  std::string cpp_received;
  bus.Subscribe("lua_ping", [&](const std::string& p) { cpp_received = p; });

  {
    engine::scripting::LuaState lua;
    ASSERT_TRUE(lua.IsValid());
    lua.RegisterEngineBindings();

    std::string err;
    ASSERT_TRUE(lua.ExecuteString(R"(
      received_from_cpp = ""
      engine.on("cpp_pong", function(payload)
        received_from_cpp = payload
      end)
      engine.emit("lua_ping", "hello_from_lua")
    )",
                                  &err))
        << err;

    EXPECT_EQ(cpp_received, "hello_from_lua");
    EXPECT_EQ(bus.ListenerCount("cpp_pong"), 1u);

    bus.Emit("cpp_pong", "hello_from_cpp");
    EXPECT_EQ(lua.GetGlobalString("received_from_cpp"), "hello_from_cpp");
  }

  // LuaState destructor must automatically unsubscribe Lua listeners.
  EXPECT_EQ(bus.ListenerCount("cpp_pong"), 0u);
  bus.Clear();
}

TEST(InputActionTest, EdgeDetectionJustPressedAndJustReleased) {
  using engine::input::Input;
  using engine::input::KeyCode;

  Input::ClearActions();
  Input::ClearSimulatedKeyStates();

  Input::BindAction("jump", {KeyCode::Space, KeyCode::W});

  // Frame 1: released
  Input::SetSimulatedKeyState(KeyCode::Space, false);
  Input::Update();
  EXPECT_FALSE(Input::IsActionPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustReleased("jump"));

  // Frame 2: pressed (rising edge)
  Input::SetSimulatedKeyState(KeyCode::Space, true);
  Input::Update();
  EXPECT_TRUE(Input::IsActionPressed("jump"));
  EXPECT_TRUE(Input::IsActionJustPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustReleased("jump"));

  // Frame 3: still held (no longer just pressed)
  Input::Update();
  EXPECT_TRUE(Input::IsActionPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustReleased("jump"));

  // Frame 4: released (falling edge)
  Input::SetSimulatedKeyState(KeyCode::Space, false);
  Input::Update();
  EXPECT_FALSE(Input::IsActionPressed("jump"));
  EXPECT_FALSE(Input::IsActionJustPressed("jump"));
  EXPECT_TRUE(Input::IsActionJustReleased("jump"));

  // Frame 5: still released
  Input::Update();
  EXPECT_FALSE(Input::IsActionJustReleased("jump"));

  Input::ClearSimulatedKeyStates();
  Input::ClearActions();
}

TEST(FramebufferTest, SpecificationDefaults) {
  engine::renderer::hal::FramebufferSpecification spec;
  EXPECT_EQ(spec.width, 1280u);
  EXPECT_EQ(spec.height, 720u);
  EXPECT_FALSE(spec.swap_chain_target);
}

TEST(AssetManagerTest, CachesRegisteredTexturesAndTracksHits) {
  engine::assets::AssetManager::Clear();

  auto dummy = std::make_shared<DummyTexture2D>(42);
  engine::assets::AssetManager::RegisterTexture("procedural/hero", dummy);

  EXPECT_TRUE(engine::assets::AssetManager::HasTexture("procedural/hero"));
  EXPECT_EQ(engine::assets::AssetManager::GetCachedTextureCount(), 1u);

  auto fetched1 = engine::assets::AssetManager::GetTexture("procedural/hero");
  auto fetched2 = engine::assets::AssetManager::GetTexture("procedural/hero");
  EXPECT_EQ(fetched1.get(), dummy.get());
  EXPECT_EQ(fetched2.get(), dummy.get());
  EXPECT_EQ(engine::assets::AssetManager::GetCacheHits(), 2u);
  EXPECT_EQ(engine::assets::AssetManager::GetCacheMisses(), 0u);

  engine::assets::AssetManager::Clear();
  EXPECT_EQ(engine::assets::AssetManager::GetCachedTextureCount(), 0u);
}

TEST(AssetManagerTest, SetAssetRootAndResolvePath) {
  const auto tmp_dir = std::filesystem::temp_directory_path() / "age_asset_root_test";
  std::filesystem::create_directories(tmp_dir);
  const auto dummy_file = tmp_dir / "dummy.txt";
  {
    std::ofstream out(dummy_file);
    out << "ok";
  }

  engine::assets::AssetManager::SetAssetRoot(tmp_dir.string());
  EXPECT_EQ(engine::assets::AssetManager::ResolvePath("dummy.txt"), dummy_file.string());
  engine::assets::AssetManager::SetAssetRoot("");

  std::filesystem::remove_all(tmp_dir);
}

TEST(LuaBindingsTest, FindEntityReturnsNilOrExactId) {
  engine::ecs::Registry reg;
  const auto e = reg.CreateEntity();
  reg.AddComponent<engine::ecs::TagComponent>(e, "ExistingTag");

  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();
  lua.BindRegistry(&reg);

  std::string err;
  ASSERT_TRUE(lua.ExecuteString(R"(
    missing_is_nil = (engine.find_entity("MissingTag") == nil) and 1 or 0
    found_id = engine.find_entity("ExistingTag")
  )",
                                &err))
      << err;

  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("missing_is_nil"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetGlobalNumber("found_id"), static_cast<double>(e));
}

TEST(LuaScriptSystemTest, OnUpdateReceivesDtAndEnvEntityId) {
  const auto script_path =
      (std::filesystem::temp_directory_path() / "age_on_update_dt_test.lua").string();
  {
    std::ofstream out(script_path);
    out << "seen_dt = 0\n"
           "seen_eid = -1\n"
           "function on_create()\nend\n"
           "function on_update(dt)\n"
           "  seen_dt = dt\n"
           "  seen_eid = entity_id\n"
           "end\n";
  }

  engine::ecs::Registry reg;
  const auto e = reg.CreateEntity();
  reg.AddComponent<engine::ecs::ScriptComponent>(e, script_path);

  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();
  lua.BindRegistry(&reg);

  engine::scripting::ScriptSystem::Update(reg, lua, 0.25f);

  EXPECT_NEAR(lua.GetEntityNumber(e, "seen_dt"), 0.25, 1e-5);
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(e, "seen_eid"), static_cast<double>(e));

  std::filesystem::remove(script_path);
}

TEST(LuaScriptSystemTest, ResolvesRelativeScriptPathViaAssetRoot) {
  const auto root_dir = std::filesystem::temp_directory_path() / "age_script_asset_root_test";
  const auto scripts_dir = root_dir / "scripts";
  std::filesystem::create_directories(scripts_dir);
  {
    std::ofstream out(scripts_dir / "mover.lua");
    out << "ran = 0\n"
           "function on_create()\n"
           "  ran = 1\n"
           "end\n"
           "function on_update(dt)\n"
           "  ran = ran + dt\n"
           "end\n";
  }

  engine::assets::AssetManager::SetAssetRoot(root_dir.string());

  engine::ecs::Registry reg;
  const auto e = reg.CreateEntity();
  reg.AddComponent<engine::ecs::ScriptComponent>(e, "scripts/mover.lua");

  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();
  lua.BindRegistry(&reg);

  engine::scripting::ScriptSystem::Update(reg, lua, 0.5f);
  EXPECT_NEAR(lua.GetEntityNumber(e, "ran"), 1.5, 1e-5);

  engine::assets::AssetManager::SetAssetRoot("");
  std::error_code ec;
  std::filesystem::remove_all(root_dir, ec);
}

TEST(LuaScriptSystemTest, RuntimeErrorInOnUpdateDoesNotBreakOtherEntities) {
  const auto root_dir = std::filesystem::temp_directory_path() / "age_script_error_isolation_test";
  std::filesystem::create_directories(root_dir);
  const auto bad_path = root_dir / "bad.lua";
  const auto good_path = root_dir / "good.lua";
  {
    std::ofstream out(bad_path);
    out << "function on_update(dt)\n"
           "  error('boom')\n"
           "end\n";
  }
  {
    std::ofstream out(good_path);
    out << "ticks = 0\n"
           "function on_update(dt)\n"
           "  ticks = ticks + 1\n"
           "end\n";
  }

  engine::ecs::Registry reg;
  const auto bad_ent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::ScriptComponent>(bad_ent, bad_path.string());
  const auto good_ent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::ScriptComponent>(good_ent, good_path.string());

  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();
  lua.BindRegistry(&reg);

  engine::scripting::ScriptSystem::Update(reg, lua, 0.016f);
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(good_ent, "ticks"), 1.0);

  std::error_code ec;
  std::filesystem::remove_all(root_dir, ec);
}
