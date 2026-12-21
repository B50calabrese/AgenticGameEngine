#include "engine/debug/debug_draw_2d.h"
#include "engine/debug/dev_console.h"
#include "engine/debug/stats_overlay.h"
#include "engine/ecs/components.h"
#include "engine/ecs/tilemap_component.h"

#include <gtest/gtest.h>

namespace engine::debug {
namespace {

TEST(DevConsoleTest, RegisterAndExecuteCommands) {
  DevConsole console;
  int value = 0;
  console.RegisterCommand("set", "Set value", [&](const std::vector<std::string>& args) {
    if (!args.empty()) {
      value = std::stoi(args[0]);
    }
    return "ok";
  });

  EXPECT_TRUE(console.Execute("set 42"));
  EXPECT_EQ(value, 42);
  EXPECT_FALSE(console.Execute("unknown_cmd"));
  EXPECT_TRUE(console.Execute("help"));
  EXPECT_FALSE(console.GetOutputLog().empty());
  EXPECT_TRUE(console.Execute("clear"));
  EXPECT_TRUE(console.GetOutputLog().empty());
}

TEST(StatsOverlayTest, UpdateComputesFpsAndFrameTime) {
  StatsOverlay overlay;
  EXPECT_TRUE(overlay.IsVisible());
  overlay.Update(0.016f);
  EXPECT_NEAR(overlay.GetFrameTimeMs(), 16.0f, 0.01f);
  EXPECT_NEAR(overlay.GetFps(), 62.5f, 0.1f);
  overlay.Toggle();
  EXPECT_FALSE(overlay.IsVisible());
}

TEST(DebugDraw2DTest, QueuesStandaloneAndEcsCommandsRespectingEnabledToggle) {
  DebugDraw2D dbg;
  EXPECT_TRUE(dbg.IsEnabled());
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 0u);

  dbg.DrawLine({0.0f, 0.0f}, {10.0f, 10.0f}, engine::renderer::draw2d::Color::White());
  dbg.DrawBox(0.0f, 0.0f, 32.0f, 32.0f, engine::renderer::draw2d::Color::Green());
  dbg.DrawCircle({16.0f, 16.0f}, 12.0f, engine::renderer::draw2d::Color::Red());
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 3u);

  engine::physics::RaycastHit2D hit;
  hit.hit = true;
  hit.point = {24.0f, 12.0f};
  hit.normal = {-1.0f, 0.0f};
  dbg.DrawRayHit({0.0f, 12.0f}, {1.0f, 0.0f}, 100.0f, hit);
  // Ray line + hit circle + normal line = 3 commands
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 6u);

  dbg.Clear();
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 0u);

  dbg.SetEnabled(false);
  EXPECT_FALSE(dbg.IsEnabled());
  dbg.DrawBox({0.0f, 0.0f}, {10.0f, 10.0f}, engine::renderer::draw2d::Color::Cyan());
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 0u);

  dbg.Toggle();
  EXPECT_TRUE(dbg.IsEnabled());

  engine::ecs::Registry registry;
  const auto solid_ent = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(solid_ent).position = {10.0f, 20.0f};
  registry.AddComponent<engine::ecs::BoxCollider2DComponent>(solid_ent).size = {16.0f, 16.0f};

  const auto trigger_ent = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(trigger_ent).position = {50.0f, 20.0f};
  auto& trigger_bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(trigger_ent);
  trigger_bc.is_trigger = true;

  const auto map_ent = registry.CreateEntity();
  registry.AddComponent<engine::ecs::Transform2DComponent>(map_ent).position = {0.0f, 0.0f};
  auto& tm = registry.AddComponent<engine::ecs::TilemapComponent>(map_ent);
  tm.map.Resize(2, 1, -1);
  tm.map.tile_size = 32.0f;
  tm.map.solid_tiles.insert(1);
  tm.map.SetTile(0, 0, 1);
  tm.map.SetTile(1, 0, 1);

  dbg.DrawColliders(registry);
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 2u);

  dbg.DrawTilemapColliders(registry);
  // Greedy merge combines the 2 adjacent solid tiles into 1 collider box
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 3u);

  engine::ecs::Camera2DComponent cam;
  cam.clamp_to_bounds = true;
  dbg.DrawCameraBounds(cam);
  // Deadzone box + 2 crosshair lines + clamp bounds box = 4 commands
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 7u);

  dbg.FlushInActiveBatch();
  EXPECT_EQ(dbg.GetQueuedCommandCount(), 0u);
}

}  // namespace
}  // namespace engine::debug
