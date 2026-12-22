#include "engine/input/input.h"

#include "engine/core/clock.h"
#include "engine/core/timestep.h"
#include "engine/input/key_codes.h"
#include "engine/input/mouse_button_codes.h"

#include <thread>

#include <gtest/gtest.h>

namespace {

using engine::core::Clock;
using engine::core::Timestep;
using engine::input::Input;
using engine::input::KeyCode;
using engine::input::MouseButton;

TEST(TimestepTest, SecondAndMillisecondConversions) {
  Timestep ts(0.016f);
  EXPECT_FLOAT_EQ(ts.GetSeconds(), 0.016f);
  EXPECT_FLOAT_EQ(ts.GetMilliseconds(), 16.0f);
  EXPECT_FLOAT_EQ(static_cast<float>(ts), 0.016f);
}

TEST(ClockTest, TickMeasuresElapsedTime) {
  Clock clock;
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  Timestep dt = clock.Tick();

  EXPECT_GT(dt.GetSeconds(), 0.005f);
  EXPECT_GT(clock.GetTotalElapsedSeconds(), 0.005f);
}

TEST(KeyCodeTest, KeyCodeValuesMatchExpected) {
  EXPECT_EQ(static_cast<int>(KeyCode::Space), 32);
  EXPECT_EQ(static_cast<int>(KeyCode::A), 65);
  EXPECT_EQ(static_cast<int>(KeyCode::Escape), 256);
  EXPECT_EQ(static_cast<int>(KeyCode::Left), 263);
  EXPECT_EQ(static_cast<int>(KeyCode::Right), 262);
  EXPECT_EQ(static_cast<int>(MouseButton::Left), 0);
  EXPECT_EQ(static_cast<int>(MouseButton::Right), 1);
}

TEST(InputTest, FallbackReturnsFalseWhenNoWindow) {
  Input::SetTargetWindow(nullptr);
  EXPECT_FALSE(Input::IsKeyPressed(KeyCode::Space));
  EXPECT_FALSE(Input::IsMouseButtonPressed(MouseButton::Left));
  auto mouse_pos = Input::GetMousePosition();
  EXPECT_FLOAT_EQ(mouse_pos.x, 0.0f);
  EXPECT_FLOAT_EQ(mouse_pos.y, 0.0f);
  EXPECT_FALSE(Input::IsMouseCaptured());
}

TEST(InputTest, MouseDeltaAccumulatesLatchesAndSuppressesToggleSpike) {
  Input::Reset();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 0.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, 0.0f);

  // First cursor sample anchors without emitting a jump spike.
  Input::OnCursorPosition(400.0, 300.0);
  Input::Update();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 0.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, 0.0f);

  // Multiple cursor callbacks accumulate until latched by Update().
  Input::OnCursorPosition(412.5, 294.0);
  Input::OnCursorPosition(415.0, 290.0);
  Input::Update();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 15.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, -10.0f);

  // Subsequent frame with no motion clears delta.
  Input::Update();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 0.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, 0.0f);

  // Simulated capture toggle resets tracking so the next warp produces zero delta.
  Input::SetMouseCaptured(true);
  Input::OnCursorPosition(100.0, 50.0);
  Input::Update();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 0.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, 0.0f);

  Input::OnCursorPosition(104.0, 56.0);
  Input::Update();
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().x, 4.0f);
  EXPECT_FLOAT_EQ(Input::GetMouseDelta().y, 6.0f);

  Input::Reset();
}

}  // namespace
