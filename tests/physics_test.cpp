#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/physics/physics_2d.h"

#include <gtest/gtest.h>

namespace engine::physics {
namespace {

using engine::ecs::BoxCollider2DComponent;
using engine::ecs::EntityId;
using engine::ecs::Registry;
using engine::ecs::RigidBody2DComponent;
using engine::ecs::Transform2DComponent;
using engine::math::Vector2;

EntityId CreateStaticBox(Registry* registry, const Vector2& pos, const Vector2& size,
                         const Vector2& offset = {0.0f, 0.0f}, bool is_trigger = false) {
  const EntityId e = registry->CreateEntity();
  auto& tf = registry->AddComponent<Transform2DComponent>(e);
  tf.position = pos;
  auto& bc = registry->AddComponent<BoxCollider2DComponent>(e);
  bc.size = size;
  bc.offset = offset;
  bc.is_trigger = is_trigger;
  return e;
}

EntityId CreateDynamicBox(Registry* registry, const Vector2& pos, const Vector2& size,
                          const Vector2& velocity = {0.0f, 0.0f}, float gravity_scale = 0.0f) {
  const EntityId e = registry->CreateEntity();
  auto& tf = registry->AddComponent<Transform2DComponent>(e);
  tf.position = pos;
  auto& rb = registry->AddComponent<RigidBody2DComponent>(e);
  rb.velocity = velocity;
  rb.gravity_scale = gravity_scale;
  auto& bc = registry->AddComponent<BoxCollider2DComponent>(e);
  bc.size = size;
  return e;
}

TEST(Physics2DTest, IntegratesLinearVelocityWithoutGravity) {
  Registry registry;
  const EntityId mover = registry.CreateEntity();
  auto& tf = registry.AddComponent<Transform2DComponent>(mover);
  tf.position = {10.0f, 20.0f};
  auto& rb = registry.AddComponent<RigidBody2DComponent>(mover);
  rb.velocity = {120.0f, -60.0f};
  rb.gravity_scale = 0.0f;

  StepPhysics2D(registry, 0.5f);

  EXPECT_FLOAT_EQ(tf.position.x, 70.0f);
  EXPECT_FLOAT_EQ(tf.position.y, -10.0f);
  EXPECT_FLOAT_EQ(rb.velocity.x, 120.0f);
  EXPECT_FLOAT_EQ(rb.velocity.y, -60.0f);
}

TEST(Physics2DTest, IntegratesSemiImplicitGravityWithPositiveAndNegativeScale) {
  Registry registry;
  const EntityId falling = CreateDynamicBox(&registry, {0.0f, 100.0f}, {16.0f, 16.0f},
                                            {10.0f, 0.0f}, /*gravity_scale=*/1.0f);
  const EntityId rising = CreateDynamicBox(&registry, {200.0f, 100.0f}, {16.0f, 16.0f},
                                           {0.0f, 0.0f}, /*gravity_scale=*/-0.5f);

  const float dt = 0.25f;
  StepPhysics2D(registry, dt);

  // falling: vy = 0 - 400 * 1.0 * 0.25 = -100; y = 100 + (-100) * 0.25 = 75
  const auto& fall_rb = registry.GetComponent<RigidBody2DComponent>(falling);
  const auto& fall_tf = registry.GetComponent<Transform2DComponent>(falling);
  EXPECT_FLOAT_EQ(fall_rb.velocity.y, -100.0f);
  EXPECT_FLOAT_EQ(fall_tf.position.x, 2.5f);
  EXPECT_FLOAT_EQ(fall_tf.position.y, 75.0f);

  // rising: vy = 0 - 400 * (-0.5) * 0.25 = +50; y = 100 + 50 * 0.25 = 112.5
  const auto& rise_rb = registry.GetComponent<RigidBody2DComponent>(rising);
  const auto& rise_tf = registry.GetComponent<Transform2DComponent>(rising);
  EXPECT_FLOAT_EQ(rise_rb.velocity.y, 50.0f);
  EXPECT_FLOAT_EQ(rise_tf.position.y, 112.5f);
}

TEST(Physics2DTest, KinematicBodySkipsIntegrationButBlocksDynamicBodies) {
  Registry registry;
  const EntityId platform =
      CreateDynamicBox(&registry, {100.0f, 100.0f}, {64.0f, 16.0f}, {50.0f, -50.0f}, 2.0f);
  registry.GetComponent<RigidBody2DComponent>(platform).is_kinematic = true;

  // Dynamic box overlapping top of kinematic platform by 4 units along Y (ox = 32, oy = 4)
  const EntityId crate =
      CreateDynamicBox(&registry, {116.0f, 112.0f}, {32.0f, 32.0f}, {0.0f, -20.0f}, 0.0f);

  StepPhysics2D(registry, 0.0f);

  // Kinematic body must not move or have velocity altered
  const auto& plat_tf = registry.GetComponent<Transform2DComponent>(platform);
  const auto& plat_rb = registry.GetComponent<RigidBody2DComponent>(platform);
  EXPECT_FLOAT_EQ(plat_tf.position.x, 100.0f);
  EXPECT_FLOAT_EQ(plat_tf.position.y, 100.0f);
  EXPECT_FLOAT_EQ(plat_rb.velocity.x, 50.0f);
  EXPECT_FLOAT_EQ(plat_rb.velocity.y, -50.0f);

  // Dynamic crate pushed upward to y = 116 (100 + 16) with vy zeroed
  const auto& crate_tf = registry.GetComponent<Transform2DComponent>(crate);
  const auto& crate_rb = registry.GetComponent<RigidBody2DComponent>(crate);
  EXPECT_FLOAT_EQ(crate_tf.position.y, 116.0f);
  EXPECT_FLOAT_EQ(crate_rb.velocity.y, 0.0f);
}

TEST(Physics2DTest, NonOverlappingAndEdgeTouchingBoxesDoNotCollide) {
  Registry registry;
  CreateStaticBox(&registry, {100.0f, 100.0f}, {32.0f, 32.0f});

  // Separated box
  const EntityId far_box =
      CreateDynamicBox(&registry, {0.0f, 0.0f}, {32.0f, 32.0f}, {5.0f, 5.0f}, 0.0f);
  // Exact right-edge touch at x = 132 (ox == 0)
  const EntityId edge_box =
      CreateDynamicBox(&registry, {132.0f, 100.0f}, {32.0f, 32.0f}, {-10.0f, 7.0f}, 0.0f);

  StepPhysics2D(registry, 0.0f);

  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(far_box).position.x, 0.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(far_box).velocity.x, 5.0f);

  // Touching boundary (ox == 0) must not push out or zero velocity
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(edge_box).position.x, 132.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(edge_box).velocity.x, -10.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(edge_box).velocity.y, 7.0f);
}

TEST(Physics2DTest, HorizontalCollisionResolvesLeftAndRightPreservingVerticalVelocity) {
  Registry registry;
  CreateStaticBox(&registry, {100.0f, 50.0f}, {40.0f, 100.0f});

  // Left-side impact: moves from x=65 to x=75 (overlaps [100,140] by ox=7, oy=32)
  const EntityId left_hitter =
      CreateDynamicBox(&registry, {65.0f, 80.0f}, {32.0f, 32.0f}, {100.0f, 25.0f}, 0.0f);
  // Right-side impact: moves from x=145 to x=135 (overlaps [100,140] by ox=5, oy=32)
  const EntityId right_hitter =
      CreateDynamicBox(&registry, {145.0f, 80.0f}, {32.0f, 32.0f}, {-100.0f, -15.0f}, 0.0f);

  StepPhysics2D(registry, 0.1f);

  const auto& left_tf = registry.GetComponent<Transform2DComponent>(left_hitter);
  const auto& left_rb = registry.GetComponent<RigidBody2DComponent>(left_hitter);
  EXPECT_FLOAT_EQ(left_tf.position.x, 68.0f);  // 100 - 32
  EXPECT_FLOAT_EQ(left_tf.position.y, 82.5f);
  EXPECT_FLOAT_EQ(left_rb.velocity.x, 0.0f);
  EXPECT_FLOAT_EQ(left_rb.velocity.y, 25.0f);

  const auto& right_tf = registry.GetComponent<Transform2DComponent>(right_hitter);
  const auto& right_rb = registry.GetComponent<RigidBody2DComponent>(right_hitter);
  EXPECT_FLOAT_EQ(right_tf.position.x, 140.0f);
  EXPECT_FLOAT_EQ(right_tf.position.y, 78.5f);
  EXPECT_FLOAT_EQ(right_rb.velocity.x, 0.0f);
  EXPECT_FLOAT_EQ(right_rb.velocity.y, -15.0f);
}

TEST(Physics2DTest, VerticalCollisionResolvesFloorAndCeilingPreservingHorizontalSlide) {
  Registry registry;
  // Floor [0, 32] in Y and Ceiling [200, 232] in Y
  CreateStaticBox(&registry, {0.0f, 0.0f}, {500.0f, 32.0f});
  CreateStaticBox(&registry, {0.0f, 200.0f}, {500.0f, 32.0f});

  const EntityId lander =
      CreateDynamicBox(&registry, {50.0f, 36.0f}, {32.0f, 32.0f}, {40.0f, -100.0f}, 0.0f);
  const EntityId jumper =
      CreateDynamicBox(&registry, {150.0f, 164.0f}, {32.0f, 32.0f}, {30.0f, 100.0f}, 0.0f);

  StepPhysics2D(registry, 0.1f);

  // lander lands on floor top y = 32, keeps horizontal vx = 40
  const auto& land_tf = registry.GetComponent<Transform2DComponent>(lander);
  const auto& land_rb = registry.GetComponent<RigidBody2DComponent>(lander);
  EXPECT_FLOAT_EQ(land_tf.position.x, 54.0f);
  EXPECT_FLOAT_EQ(land_tf.position.y, 32.0f);
  EXPECT_FLOAT_EQ(land_rb.velocity.x, 40.0f);
  EXPECT_FLOAT_EQ(land_rb.velocity.y, 0.0f);

  // jumper stops against ceiling bottom y = 200 - 32 = 168, keeps vx = 30
  const auto& jump_tf = registry.GetComponent<Transform2DComponent>(jumper);
  const auto& jump_rb = registry.GetComponent<RigidBody2DComponent>(jumper);
  EXPECT_FLOAT_EQ(jump_tf.position.x, 153.0f);
  EXPECT_FLOAT_EQ(jump_tf.position.y, 168.0f);
  EXPECT_FLOAT_EQ(jump_rb.velocity.x, 30.0f);
  EXPECT_FLOAT_EQ(jump_rb.velocity.y, 0.0f);
}

TEST(Physics2DTest, ColliderOffsetsAreRespectedInWorldSpace) {
  Registry registry;
  // Static entity at (0, 0) whose collider is offset to [100, 132] x [50, 82]
  CreateStaticBox(&registry, {0.0f, 0.0f}, {32.0f, 32.0f}, /*offset=*/{100.0f, 50.0f});

  // Dynamic entity at (60, 50) with offset (12, 0) -> world AABB [72, 104] x [50, 82] (ox = 4)
  const EntityId actor = CreateDynamicBox(&registry, {60.0f, 50.0f}, {32.0f, 32.0f}, {10.0f, 0.0f});
  registry.GetComponent<BoxCollider2DComponent>(actor).offset = {12.0f, 0.0f};

  StepPhysics2D(registry, 0.0f);

  // Pushed left by 4 -> position.x = 56 so world AABB is [68, 100]
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(actor).position.x, 56.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(actor).velocity.x, 0.0f);
}

TEST(Physics2DTest, TriggerCollidersDoNotBlockMovementOrZeroVelocity) {
  Registry registry;
  // Trigger zone overlapping dynamic body
  CreateStaticBox(&registry, {50.0f, 50.0f}, {64.0f, 64.0f}, {0.0f, 0.0f}, /*is_trigger=*/true);
  // Solid wall
  CreateStaticBox(&registry, {200.0f, 50.0f}, {64.0f, 64.0f});

  const EntityId solid_actor =
      CreateDynamicBox(&registry, {60.0f, 60.0f}, {16.0f, 16.0f}, {20.0f, 10.0f}, 0.0f);
  const EntityId trigger_actor =
      CreateDynamicBox(&registry, {210.0f, 60.0f}, {16.0f, 16.0f}, {-20.0f, 5.0f}, 0.0f);
  registry.GetComponent<BoxCollider2DComponent>(trigger_actor).is_trigger = true;

  StepPhysics2D(registry, 0.5f);

  // solid_actor passes unobstructed through static trigger
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(solid_actor).position.x, 70.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(solid_actor).position.y, 65.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(solid_actor).velocity.x, 20.0f);

  // trigger_actor passes unobstructed through solid wall
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(trigger_actor).position.x, 200.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(trigger_actor).position.y, 62.5f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(trigger_actor).velocity.x, -20.0f);
}

TEST(Physics2DTest, DynamicVsDynamicOverlapSeparatesOnceToExactContact) {
  Registry registry;
  // Two 32x32 dynamic bodies overlapping by 4 units along X ([0, 32] and [28, 60], oy = 32)
  const EntityId a = CreateDynamicBox(&registry, {0.0f, 0.0f}, {32.0f, 32.0f}, {15.0f, 0.0f});
  const EntityId b = CreateDynamicBox(&registry, {28.0f, 0.0f}, {32.0f, 32.0f}, {-15.0f, 0.0f});

  StepPhysics2D(registry, 0.0f);

  const float ax = registry.GetComponent<Transform2DComponent>(a).position.x;
  const float bx = registry.GetComponent<Transform2DComponent>(b).position.x;
  // After first body resolves by 4 units, live transform lookup prevents a second 4-unit push
  EXPECT_FLOAT_EQ(bx - ax, 32.0f);
}

TEST(Physics2DTest, ZeroAndNegativeTimestepEdgeCases) {
  Registry registry;
  const EntityId body =
      CreateDynamicBox(&registry, {10.0f, 20.0f}, {16.0f, 16.0f}, {100.0f, -50.0f}, 1.0f);

  // Zero timestep: zero displacement and unchanged velocity when non-overlapping
  StepPhysics2D(registry, 0.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(body).position.x, 10.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(body).position.y, 20.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(body).velocity.x, 100.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(body).velocity.y, -50.0f);

  // Negative timestep: guarded no-op
  StepPhysics2D(registry, -0.5f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(body).position.x, 10.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(body).position.y, 20.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(body).velocity.x, 100.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(body).velocity.y, -50.0f);
}

TEST(Physics2DTest, EmptyRegistryZeroVelocityAndDegenerateColliderSizesAreSafe) {
  Registry empty_registry;
  StepPhysics2D(empty_registry, 1.0f / 60.0f);
  EXPECT_EQ(empty_registry.AliveCount(), 0u);

  Registry registry;
  // Stationary dynamic body (zero velocity, zero gravity)
  const EntityId idle = CreateDynamicBox(&registry, {50.0f, 50.0f}, {32.0f, 32.0f});
  // Degenerate zero-size and negative-size colliders inside idle's bounds
  CreateStaticBox(&registry, {55.0f, 55.0f}, {0.0f, 0.0f});
  CreateStaticBox(&registry, {60.0f, 60.0f}, {-10.0f, -10.0f});

  StepPhysics2D(registry, 1.0f / 60.0f);

  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(idle).position.x, 50.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(idle).position.y, 50.0f);
}

TEST(Physics2DTest, EqualOverlapAndConcentricCentersResolveDeterministically) {
  Registry registry;
  CreateStaticBox(&registry, {100.0f, 100.0f}, {32.0f, 32.0f});
  const EntityId twin =
      CreateDynamicBox(&registry, {100.0f, 100.0f}, {32.0f, 32.0f}, {5.0f, -5.0f}, 0.0f);

  StepPhysics2D(registry, 0.0f);

  // Equal ox == oy (32 == 32) takes the else branch (Y axis), and equal centers pick dir = +1
  const auto& tf = registry.GetComponent<Transform2DComponent>(twin);
  const auto& rb = registry.GetComponent<RigidBody2DComponent>(twin);
  EXPECT_FLOAT_EQ(tf.position.x, 100.0f);
  EXPECT_FLOAT_EQ(tf.position.y, 132.0f);
  EXPECT_FLOAT_EQ(rb.velocity.x, 5.0f);
  EXPECT_FLOAT_EQ(rb.velocity.y, 0.0f);
}

TEST(Physics2DTest, LinearDragDampsVelocityOverTime) {
  Registry registry;
  const EntityId body =
      CreateDynamicBox(&registry, {0.0f, 0.0f}, {16.0f, 16.0f}, {100.0f, 50.0f}, 0.0f);
  registry.GetComponent<RigidBody2DComponent>(body).drag = 2.0f;

  StepPhysics2D(registry, 0.5f);

  const auto& rb = registry.GetComponent<RigidBody2DComponent>(body);
  EXPECT_NEAR(rb.velocity.x, 100.0f * std::exp(-1.0f), 1e-3f);
  EXPECT_NEAR(rb.velocity.y, 50.0f * std::exp(-1.0f), 1e-3f);
}

TEST(Physics2DTest, OneWayPlatformPassesFromBelowAndLandsFromAbove) {
  Registry registry;
  const EntityId plat = CreateStaticBox(&registry, {0.0f, 100.0f}, {100.0f, 16.0f});
  registry.GetComponent<BoxCollider2DComponent>(plat).is_one_way = true;

  // 1. Jumping upward through platform from below passes cleanly without stopping.
  const EntityId jumper =
      CreateDynamicBox(&registry, {30.0f, 90.0f}, {20.0f, 20.0f}, {0.0f, 200.0f}, 0.0f);
  StepPhysics2D(registry, 0.05f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(jumper).velocity.y, 200.0f);
  EXPECT_NEAR(registry.GetComponent<Transform2DComponent>(jumper).position.y, 100.0f, 1e-4f);

  // 2. Side/bottom overlap descending while already below platform top also passes cleanly.
  registry.GetComponent<Transform2DComponent>(jumper).position = {30.0f, 95.0f};
  registry.GetComponent<RigidBody2DComponent>(jumper).velocity = {0.0f, -50.0f};
  StepPhysics2D(registry, 0.05f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(jumper).velocity.y, -50.0f);

  // 3. Descending from above platform top (116) lands cleanly on top at y = 116.
  registry.GetComponent<Transform2DComponent>(jumper).position = {30.0f, 118.0f};
  registry.GetComponent<RigidBody2DComponent>(jumper).velocity = {0.0f, -100.0f};
  StepPhysics2D(registry, 0.05f);
  EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(jumper).position.y, 116.0f);
  EXPECT_FLOAT_EQ(registry.GetComponent<RigidBody2DComponent>(jumper).velocity.y, 0.0f);
}

TEST(Physics2DTest, CircleCollidersAndQueriesHandleCircleVsCircleAndCircleVsBox) {
  Registry registry;

  const EntityId ball_a = registry.CreateEntity();
  registry.AddComponent<Transform2DComponent>(ball_a).position = {0.0f, 0.0f};
  registry.AddComponent<RigidBody2DComponent>(ball_a).velocity = {0.0f, 0.0f};
  auto& cc_a = registry.AddComponent<engine::ecs::CircleCollider2DComponent>(ball_a);
  cc_a.radius = 20.0f;

  const EntityId ball_b = registry.CreateEntity();
  registry.AddComponent<Transform2DComponent>(ball_b).position = {30.0f, 0.0f};
  auto& cc_b = registry.AddComponent<engine::ecs::CircleCollider2DComponent>(ball_b);
  cc_b.radius = 20.0f;

  // Overlap = 10 along X -> ball_a pushed left by 10 to x = -10
  StepPhysics2D(registry, 0.0f);
  EXPECT_NEAR(registry.GetComponent<Transform2DComponent>(ball_a).position.x, -10.0f, 1e-4f);

  // Circle vs Box push-out & queries
  const EntityId wall = CreateStaticBox(&registry, {40.0f, -20.0f}, {20.0f, 40.0f});
  registry.GetComponent<Transform2DComponent>(ball_a).position = {25.0f, 0.0f};
  StepPhysics2D(registry, 0.0f);
  EXPECT_LE(registry.GetComponent<Transform2DComponent>(ball_a).position.x, 20.0f + 1e-3f);

  const auto hit = Raycast2D(registry, {0.0f, 0.0f}, {1.0f, 0.0f}, 200.0f, 0xFFFFFFFFu, ball_b);
  ASSERT_TRUE(hit.hit);
  EXPECT_EQ(hit.entity, ball_a);
  EXPECT_NEAR(hit.distance, 0.0f, 1e-3f);
  (void)wall;

  const auto circle_hits = OverlapCircle(registry, {28.0f, 0.0f}, 5.0f);
  EXPECT_FALSE(circle_hits.empty());
  const auto box_hits = OverlapBox(registry, {-5.0f, -5.0f}, {5.0f, 5.0f});
  EXPECT_FALSE(box_hits.empty());
}

TEST(Physics2DTest, SpatialHashBroadphaseDetectsMultiCellAndLargeSetCollisions) {
  Registry registry;
  SetPhysicsBroadphaseCellSize(32.0f);
  EXPECT_FLOAT_EQ(GetPhysicsBroadphaseCellSize(), 32.0f);

  // Large floor spanning many hash cells + 120 small bodies across wide world coordinates
  CreateStaticBox(&registry, {-500.0f, 0.0f}, {2000.0f, 16.0f});
  std::vector<EntityId> bodies;
  for (int i = 0; i < 120; ++i) {
    const float x = -400.0f + static_cast<float>(i) * 14.0f;
    bodies.push_back(CreateDynamicBox(&registry, {x, 12.0f}, {10.0f, 10.0f}));
  }

  StepPhysics2D(registry, 0.0f);
  for (const auto eid : bodies) {
    EXPECT_FLOAT_EQ(registry.GetComponent<Transform2DComponent>(eid).position.y, 16.0f);
  }
  SetPhysicsBroadphaseCellSize(64.0f);
}

TEST(Physics2DTest, ConstQueriesAndLifetimeSafeContactCache) {
  {
    Registry registry;
    const EntityId a = registry.CreateEntity();
    registry.AddComponent<Transform2DComponent>(a, Transform2DComponent{{0.0f, 0.0f}});
    registry.AddComponent<BoxCollider2DComponent>(
        a, BoxCollider2DComponent{{20.0f, 20.0f}, {0.0f, 0.0f}, true});

    const EntityId b = registry.CreateEntity();
    registry.AddComponent<Transform2DComponent>(b, Transform2DComponent{{10.0f, 0.0f}});
    registry.AddComponent<BoxCollider2DComponent>(
        b, BoxCollider2DComponent{{20.0f, 20.0f}, {0.0f, 0.0f}, true});

    int enter_count = 0;
    registry.Events().Subscribe(a, "trigger_enter",
                                [&](const engine::ecs::EntityEvent&) { ++enter_count; });

    StepPhysics2D(registry, 0.0f);
    EXPECT_EQ(enter_count, 1);

    const Registry& const_reg = registry;
    const RaycastHit2D hit = Raycast2D(const_reg, {-10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f);
    EXPECT_TRUE(hit.hit);
    EXPECT_FALSE(OverlapCircle(const_reg, {15.0f, 10.0f}, 5.0f).empty());
    EXPECT_FALSE(OverlapBox(const_reg, {0.0f, 0.0f}, {15.0f, 15.0f}).empty());

    ResetPhysicsContacts(registry);
  }

  // Fresh registry after previous one was destroyed should emit trigger_enter cleanly.
  Registry fresh;
  const EntityId c = fresh.CreateEntity();
  fresh.AddComponent<Transform2DComponent>(c, Transform2DComponent{{0.0f, 0.0f}});
  fresh.AddComponent<BoxCollider2DComponent>(
      c, BoxCollider2DComponent{{20.0f, 20.0f}, {0.0f, 0.0f}, true});
  const EntityId d = fresh.CreateEntity();
  fresh.AddComponent<Transform2DComponent>(d, Transform2DComponent{{10.0f, 0.0f}});
  fresh.AddComponent<BoxCollider2DComponent>(
      d, BoxCollider2DComponent{{20.0f, 20.0f}, {0.0f, 0.0f}, true});

  int fresh_enter = 0;
  fresh.Events().Subscribe(c, "trigger_enter",
                           [&](const engine::ecs::EntityEvent&) { ++fresh_enter; });
  StepPhysics2D(fresh, 0.0f);
  EXPECT_EQ(fresh_enter, 1);
  ResetPhysicsContacts(fresh);
}

}  // namespace
}  // namespace engine::physics
