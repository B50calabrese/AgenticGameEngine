#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/input/input.h"
#include "engine/physics/physics_2d.h"
#include "engine/ui/rect.h"
#include "engine/ui/ui_context.h"

#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

TEST(UITest, AnchorRectLayoutCalculations) {
  const engine::ui::Rect viewport{0.0f, 0.0f, 1000.0f, 600.0f};

  const auto tl = engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::TopLeft,
                                                  {200.0f, 50.0f}, {0.0f, 0.0f}, 10.0f);
  EXPECT_FLOAT_EQ(tl.x, 10.0f);
  EXPECT_FLOAT_EQ(tl.y, 540.0f);

  const auto br = engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::BottomRight,
                                                  {120.0f, 40.0f}, {0.0f, 0.0f}, 15.0f);
  EXPECT_FLOAT_EQ(br.x, 865.0f);
  EXPECT_FLOAT_EQ(br.y, 15.0f);

  const auto center =
      engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::Center, {100.0f, 100.0f});
  EXPECT_FLOAT_EQ(center.x, 450.0f);
  EXPECT_FLOAT_EQ(center.y, 250.0f);

  const auto stretch = engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::Stretch,
                                                       {0.0f, 0.0f}, {0.0f, 0.0f}, 20.0f);
  EXPECT_FLOAT_EQ(stretch.x, 20.0f);
  EXPECT_FLOAT_EQ(stretch.y, 20.0f);
  EXPECT_FLOAT_EQ(stretch.width, 960.0f);
  EXPECT_FLOAT_EQ(stretch.height, 560.0f);
}

TEST(UITest, SliderToggleTextInputAndFocusNavigation) {
  engine::ui::UIContext ui;
  float slider_val = 0.0f;
  bool toggle_val = false;
  std::string text = "Hi";

  const engine::ui::Rect slider_r{0.0f, 0.0f, 100.0f, 20.0f};
  const engine::ui::Rect toggle_r{0.0f, 30.0f, 100.0f, 20.0f};
  const engine::ui::Rect input_r{0.0f, 60.0f, 100.0f, 20.0f};

  // Drag slider at x=75 -> 0.75
  ui.BeginFrame({75.0f, 10.0f}, true);
  EXPECT_TRUE(ui.Slider("s1", slider_r, &slider_val, 0.0f, 1.0f, "V", nullptr));
  EXPECT_NEAR(slider_val, 0.75f, 1e-4f);
  ui.Toggle("t1", toggle_r, &toggle_val, "T", nullptr);
  ui.TextInput("i1", input_r, &text, 16, nullptr);
  ui.EndFrame();

  // Focus next moves from s1 -> t1, then ActivateFocused toggles t1!
  ui.FocusNext();
  EXPECT_EQ(ui.GetFocusedId(), "t1");
  ui.ActivateFocused();
  ui.BeginFrame({0.0f, 0.0f}, false);
  ui.Slider("s1", slider_r, &slider_val, 0.0f, 1.0f, "V", nullptr);
  EXPECT_TRUE(ui.Toggle("t1", toggle_r, &toggle_val, "T", nullptr));
  EXPECT_TRUE(toggle_val);
  ui.TextInput("i1", input_r, &text, 16, nullptr);
  ui.EndFrame();

  // Focus input i1 and push typed chars + backspace
  ui.SetFocusedId("i1");
  engine::input::Input::PushChar('!');
  engine::input::Input::PushChar('?');
  engine::input::Input::PushChar('\b');
  ui.BeginFrame({0.0f, 0.0f}, false);
  EXPECT_TRUE(ui.TextInput("i1", input_r, &text, 16, nullptr));
  EXPECT_EQ(text, "Hi!");
  ui.EndFrame();
}

TEST(Physics2DTest, LayerMaskFilteringAndTriggerEnterExitEvents) {
  engine::ecs::Registry reg;
  constexpr std::uint32_t kLayerPlayer = 0x1u;
  constexpr std::uint32_t kLayerGhost = 0x2u;
  constexpr std::uint32_t kLayerTrigger = 0x4u;

  const auto player = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(player, engine::math::Vector2(0.0f, 0.0f));
  reg.AddComponent<engine::ecs::RigidBody2DComponent>(player, engine::math::Vector2(100.0f, 0.0f),
                                                      0.0f, 0.0f, false);
  reg.AddComponent<engine::ecs::BoxCollider2DComponent>(
      player, engine::math::Vector2(20.0f, 20.0f), engine::math::Vector2(0.0f, 0.0f), false,
      kLayerPlayer,
      kLayerPlayer | kLayerTrigger);  // Ignores kLayerGhost!

  // Ghost wall at x=15 (overlapping player, but masked out!)
  const auto ghost_wall = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(ghost_wall,
                                                      engine::math::Vector2(15.0f, 0.0f));
  reg.AddComponent<engine::ecs::BoxCollider2DComponent>(
      ghost_wall, engine::math::Vector2(20.0f, 20.0f), engine::math::Vector2(0.0f, 0.0f), false,
      kLayerGhost, kLayerGhost);

  // Trigger zone at x=25
  const auto trigger = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(trigger, engine::math::Vector2(25.0f, 0.0f));
  reg.AddComponent<engine::ecs::BoxCollider2DComponent>(
      trigger, engine::math::Vector2(20.0f, 20.0f), engine::math::Vector2(0.0f, 0.0f), true,
      kLayerTrigger, kLayerPlayer);

  std::vector<std::string> events;
  reg.Events().Subscribe(player, "trigger_enter",
                         [&](engine::ecs::EntityEvent&) { events.push_back("trigger_enter"); });
  reg.Events().Subscribe(player, "trigger_exit",
                         [&](engine::ecs::EntityEvent&) { events.push_back("trigger_exit"); });

  // Step 1: player moves to x=10 -> passes right through ghost_wall, enters trigger!
  engine::physics::StepPhysics2D(reg, 0.1f);
  EXPECT_NEAR(reg.GetComponent<engine::ecs::Transform2DComponent>(player).position.x, 10.0f, 1e-4f);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0], "trigger_enter");

  // Step 2: move far past trigger -> fires trigger_exit
  reg.GetComponent<engine::ecs::Transform2DComponent>(player).position.x = 100.0f;
  engine::physics::StepPhysics2D(reg, 0.01f);
  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1], "trigger_exit");
  engine::physics::ResetPhysicsContacts(reg);
}

TEST(Physics2DTest, Raycast2DAndOverlapCircleQueries) {
  engine::ecs::Registry reg;
  const auto wall_a = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(wall_a, engine::math::Vector2(100.0f, 0.0f));
  reg.AddComponent<engine::ecs::BoxCollider2DComponent>(wall_a, engine::math::Vector2(40.0f, 40.0f),
                                                        engine::math::Vector2(0.0f, 0.0f), false,
                                                        0x1u, 0xFFFFFFFFu);

  const auto wall_b = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(wall_b, engine::math::Vector2(200.0f, 0.0f));
  reg.AddComponent<engine::ecs::BoxCollider2DComponent>(wall_b, engine::math::Vector2(40.0f, 40.0f),
                                                        engine::math::Vector2(0.0f, 0.0f), false,
                                                        0x2u, 0xFFFFFFFFu);

  // Raycast hitting nearest wall_a
  const auto hit =
      engine::physics::Raycast2D(reg, {0.0f, 20.0f}, {1.0f, 0.0f}, 500.0f, 0xFFFFFFFFu);
  ASSERT_TRUE(hit.hit);
  EXPECT_EQ(hit.entity, wall_a);
  EXPECT_NEAR(hit.distance, 100.0f, 1e-3f);
  EXPECT_NEAR(hit.point.x, 100.0f, 1e-3f);
  EXPECT_NEAR(hit.normal.x, -1.0f, 1e-3f);

  // Mask 0x2 skips wall_a and hits wall_b!
  const auto hit_b = engine::physics::Raycast2D(reg, {0.0f, 20.0f}, {1.0f, 0.0f}, 500.0f, 0x2u);
  ASSERT_TRUE(hit_b.hit);
  EXPECT_EQ(hit_b.entity, wall_b);
  EXPECT_NEAR(hit_b.distance, 200.0f, 1e-3f);

  // OverlapCircle around (120, 20) radius 25 hits wall_a only
  const auto nearby = engine::physics::OverlapCircle(reg, {120.0f, 20.0f}, 25.0f);
  ASSERT_EQ(nearby.size(), 1u);
  EXPECT_EQ(nearby[0], wall_a);
}

TEST(Camera2DTest, FollowDeadzoneBoundsZoomShakeAndScreenToWorld) {
  engine::ecs::Registry reg;
  const auto target = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(target,
                                                      engine::math::Vector2(800.0f, 400.0f));

  const auto cam_entity = reg.CreateEntity();
  auto& cam = reg.AddComponent<engine::ecs::Camera2DComponent>(cam_entity);
  cam.viewport_width = 800.0f;
  cam.viewport_height = 600.0f;
  cam.position = {400.0f, 300.0f};
  cam.target = target;
  cam.follow_smoothing = 0.0f;  // Snap outside deadzone for deterministic test
  cam.deadzone = {50.0f, 50.0f};
  cam.clamp_to_bounds = true;
  cam.bounds_min = {0.0f, 0.0f};
  cam.bounds_max = {1000.0f, 800.0f};
  cam.zoom = 2.0f;

  cam.AddTrauma(0.8f);
  engine::ecs::Camera2DSystem::Update(reg, 0.1f);

  // Target is 800, deadzone 50 -> desired x=750, half_w=200 -> max_x=800 -> stays 750
  EXPECT_NEAR(cam.position.x, 750.0f, 1e-3f);
  EXPECT_NEAR(cam.position.y, 350.0f, 1e-3f);
  EXPECT_LT(cam.trauma, 0.8f);

  // ScreenToWorld <-> WorldToScreen round-trip
  const engine::math::Vector2 world_pt{612.5f, 290.0f};
  const auto screen_pt = engine::ecs::Camera2DSystem::WorldToScreen(cam, world_pt);
  const auto back = engine::ecs::Camera2DSystem::ScreenToWorld(cam, screen_pt);
  EXPECT_NEAR(back.x, world_pt.x, 1e-3f);
  EXPECT_NEAR(back.y, world_pt.y, 1e-3f);
}
