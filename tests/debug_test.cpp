#include <gtest/gtest.h>

#include "engine/debug/dev_console.h"
#include "engine/debug/stats_overlay.h"

namespace engine::debug {
namespace {

TEST(DevConsoleTest, RegisterAndExecuteCommands) {
  DevConsole console;
  int value = 0;
  console.RegisterCommand("set", "Set value",
                          [&](const std::vector<std::string>& args) {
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

}  // namespace
}  // namespace engine::debug
