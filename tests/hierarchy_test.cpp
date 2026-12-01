#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>

#include "engine/ecs/components.h"
#include "engine/ecs/entity_events.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/scripting/lua_state.h"

namespace {

using engine::ecs::EntityEvent;
using engine::ecs::EntityId;
using engine::ecs::Hierarchy;
using engine::ecs::HierarchyComponent;
using engine::ecs::kNullEntity;
using engine::ecs::Registry;
using engine::ecs::Transform2DComponent;
using engine::ecs::TransformHierarchySystem;
using engine::ecs::WorldTransform2DComponent;
using engine::math::Vector2;

constexpr float kPi = 3.14159265358979323846f;

}  // namespace

TEST(HierarchyTest, SetParentLinksAndReparentsSiblings) {
  Registry reg;
  const EntityId p1 = reg.CreateEntity();
  const EntityId p2 = reg.CreateEntity();
  const EntityId c1 = reg.CreateEntity();
  const EntityId c2 = reg.CreateEntity();
  const EntityId c3 = reg.CreateEntity();

  ASSERT_TRUE(Hierarchy::SetParent(reg, c1, p1));
  ASSERT_TRUE(Hierarchy::SetParent(reg, c2, p1));
  ASSERT_TRUE(Hierarchy::SetParent(reg, c3, p1));

  EXPECT_EQ(reg.GetComponent<HierarchyComponent>(p1).child_count, 3u);
  const std::vector<EntityId> expected_p1 = {c1, c2, c3};
  EXPECT_EQ(Hierarchy::GetChildren(reg, p1), expected_p1);

  // Reparent middle sibling c2 under p2
  ASSERT_TRUE(Hierarchy::SetParent(reg, c2, p2));
  EXPECT_EQ(reg.GetComponent<HierarchyComponent>(p1).child_count, 2u);
  const std::vector<EntityId> expected_after = {c1, c3};
  EXPECT_EQ(Hierarchy::GetChildren(reg, p1), expected_after);

  EXPECT_EQ(Hierarchy::GetParent(reg, c2), p2);
  const std::vector<EntityId> expected_p2 = {c2};
  EXPECT_EQ(Hierarchy::GetChildren(reg, p2), expected_p2);

  // Detach c1 to root
  Hierarchy::ClearParent(reg, c1);
  EXPECT_EQ(Hierarchy::GetParent(reg, c1), kNullEntity);
  const std::vector<EntityId> expected_single = {c3};
  EXPECT_EQ(Hierarchy::GetChildren(reg, p1), expected_single);
}

TEST(HierarchyTest, RejectsCyclesAndSelfParenting) {
  Registry reg;
  const EntityId a = reg.CreateEntity();
  const EntityId b = reg.CreateEntity();
  const EntityId c = reg.CreateEntity();

  ASSERT_TRUE(Hierarchy::SetParent(reg, b, a));
  ASSERT_TRUE(Hierarchy::SetParent(reg, c, b));

  EXPECT_FALSE(Hierarchy::SetParent(reg, a, a));
  EXPECT_FALSE(Hierarchy::SetParent(reg, a, b));
  EXPECT_FALSE(Hierarchy::SetParent(reg, a, c));

  EXPECT_EQ(Hierarchy::GetParent(reg, a), kNullEntity);
  EXPECT_EQ(Hierarchy::GetRoot(reg, c), a);
  EXPECT_TRUE(Hierarchy::IsDescendantOf(reg, c, a));
}

TEST(HierarchyTest, WorldTransformComposesTranslationRotationScale) {
  Registry reg;
  const EntityId parent = reg.CreateEntity();
  const EntityId child = reg.CreateEntity();

  // Parent at (100, 50), scaled x2, rotated +90 deg (+pi/2)
  reg.AddComponent<Transform2DComponent>(parent, Vector2(100.0f, 50.0f),
                                         Vector2(2.0f, 2.0f), 0.5f * kPi);
  // Child local offset (10, 0) -> scaled (20, 0) -> rotated +90 deg -> (0, 20)
  // World position should be (100, 70)
  reg.AddComponent<Transform2DComponent>(child, Vector2(10.0f, 0.0f),
                                         Vector2(0.5f, 0.5f), 0.25f * kPi);

  ASSERT_TRUE(Hierarchy::SetParent(reg, child, parent));
  TransformHierarchySystem::Update(reg);

  const auto* wt = reg.TryGetComponent<WorldTransform2DComponent>(child);
  ASSERT_NE(wt, nullptr);
  EXPECT_NEAR(wt->position.x, 100.0f, 1e-4f);
  EXPECT_NEAR(wt->position.y, 70.0f, 1e-4f);
  EXPECT_NEAR(wt->scale.x, 1.0f, 1e-4f);
  EXPECT_NEAR(wt->scale.y, 1.0f, 1e-4f);
  EXPECT_NEAR(wt->rotation_radians, 0.75f * kPi, 1e-4f);
}

TEST(HierarchyTest, KeepWorldTransformOnReparent) {
  Registry reg;
  const EntityId parent = reg.CreateEntity();
  const EntityId child = reg.CreateEntity();

  reg.AddComponent<Transform2DComponent>(parent, Vector2(50.0f, 20.0f),
                                         Vector2(2.0f, 2.0f), 0.5f * kPi);
  reg.AddComponent<Transform2DComponent>(child, Vector2(50.0f, 40.0f),
                                         Vector2(1.0f, 1.0f), 0.0f);

  ASSERT_TRUE(Hierarchy::SetParent(reg, child, parent, true));
  TransformHierarchySystem::Update(reg);

  const auto& wt = reg.GetComponent<WorldTransform2DComponent>(child);
  EXPECT_NEAR(wt.position.x, 50.0f, 1e-4f);
  EXPECT_NEAR(wt.position.y, 40.0f, 1e-4f);
  EXPECT_NEAR(wt.scale.x, 1.0f, 1e-4f);
  EXPECT_NEAR(wt.rotation_radians, 0.0f, 1e-4f);

  Hierarchy::ClearParent(reg, child, true);
  const auto& local = reg.GetComponent<Transform2DComponent>(child);
  EXPECT_NEAR(local.position.x, 50.0f, 1e-4f);
  EXPECT_NEAR(local.position.y, 40.0f, 1e-4f);
}

TEST(HierarchyTest, CascadeDestroyRemovesDescendantsAndUnlinks) {
  Registry reg;
  const EntityId root = reg.CreateEntity();
  const EntityId mid = reg.CreateEntity();
  const EntityId leaf1 = reg.CreateEntity();
  const EntityId leaf2 = reg.CreateEntity();
  const EntityId keep_sibling = reg.CreateEntity();

  Hierarchy::SetParent(reg, mid, root);
  Hierarchy::SetParent(reg, keep_sibling, root);
  Hierarchy::SetParent(reg, leaf1, mid);
  Hierarchy::SetParent(reg, leaf2, mid);

  reg.DestroyEntity(mid);

  EXPECT_TRUE(reg.IsAlive(root));
  EXPECT_TRUE(reg.IsAlive(keep_sibling));
  EXPECT_FALSE(reg.IsAlive(mid));
  EXPECT_FALSE(reg.IsAlive(leaf1));
  EXPECT_FALSE(reg.IsAlive(leaf2));

  EXPECT_EQ(reg.GetComponent<HierarchyComponent>(root).child_count, 1u);
  const std::vector<EntityId> remaining = {keep_sibling};
  EXPECT_EQ(Hierarchy::GetChildren(reg, root), remaining);
}

TEST(HierarchyTest, FlushDestroyedHandlesParentAndChildInQueue) {
  Registry reg;
  const EntityId parent = reg.CreateEntity();
  const EntityId child = reg.CreateEntity();
  Hierarchy::SetParent(reg, child, parent);

  int destroy_signals = 0;
  reg.OnEntityDestroyed([&](Registry&, EntityId) { ++destroy_signals; });

  reg.QueueDestroy(parent);
  reg.QueueDestroy(child);
  reg.FlushDestroyed();

  EXPECT_EQ(reg.AliveCount(), 0u);
  EXPECT_EQ(destroy_signals, 2);
}

TEST(EntityEventsTest, EmitToOnlyHitsTarget) {
  Registry reg;
  const EntityId parent = reg.CreateEntity();
  const EntityId target = reg.CreateEntity();
  const EntityId sibling = reg.CreateEntity();
  Hierarchy::SetParent(reg, target, parent);
  Hierarchy::SetParent(reg, sibling, parent);

  std::vector<EntityId> hits;
  reg.Events().Subscribe(parent, "ping",
                         [&](EntityEvent&) { hits.push_back(parent); });
  reg.Events().Subscribe(target, "ping",
                         [&](EntityEvent&) { hits.push_back(target); });
  reg.Events().Subscribe(sibling, "ping",
                         [&](EntityEvent&) { hits.push_back(sibling); });

  EXPECT_FALSE(reg.Events().EmitTo(target, "ping", "hello"));
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_EQ(hits[0], target);
}

TEST(EntityEventsTest, EmitUpBubblesAndStopsWhenConsumed) {
  Registry reg;
  const EntityId grand = reg.CreateEntity();
  const EntityId tank = reg.CreateEntity();
  const EntityId turret = reg.CreateEntity();
  const EntityId barrel = reg.CreateEntity();

  Hierarchy::SetParent(reg, tank, grand);
  Hierarchy::SetParent(reg, turret, tank);
  Hierarchy::SetParent(reg, barrel, turret);

  std::vector<EntityId> visited;
  reg.Events().Subscribe(barrel, "hit",
                         [&](EntityEvent&) { visited.push_back(barrel); });
  reg.Events().Subscribe(turret, "hit", [&](EntityEvent& ev) {
    EXPECT_EQ(ev.target, barrel);
    EXPECT_EQ(ev.current, turret);
    visited.push_back(turret);
  });
  reg.Events().Subscribe(tank, "hit", [&](EntityEvent& ev) {
    visited.push_back(tank);
    ev.consumed = true;
  });
  reg.Events().Subscribe(grand, "hit",
                         [&](EntityEvent&) { visited.push_back(grand); });

  EXPECT_TRUE(reg.Events().EmitUp(barrel, "hit", "25"));
  const std::vector<EntityId> expected = {barrel, turret, tank};
  EXPECT_EQ(visited, expected);
}

TEST(EntityEventsTest, EmitDownPreOrderAndPrunesConsumedBranch) {
  Registry reg;
  const EntityId tank = reg.CreateEntity();
  const EntityId turret = reg.CreateEntity();
  const EntityId barrel = reg.CreateEntity();
  const EntityId shield = reg.CreateEntity();
  const EntityId glow = reg.CreateEntity();
  const EntityId moon = reg.CreateEntity();

  Hierarchy::SetParent(reg, turret, tank);
  Hierarchy::SetParent(reg, barrel, turret);
  Hierarchy::SetParent(reg, shield, tank);
  Hierarchy::SetParent(reg, glow, shield);
  Hierarchy::SetParent(reg, moon, tank);

  std::vector<EntityId> visited;
  auto track = [&](EntityId id, bool consume) {
    reg.Events().Subscribe(id, "flash", [&, id, consume](EntityEvent& ev) {
      visited.push_back(id);
      if (consume) {
        ev.consumed = true;
      }
    });
  };

  track(tank, false);
  track(turret, false);
  track(barrel, false);
  track(shield, true);  // Consumes -> prunes `glow`!
  track(glow, false);
  track(moon, false);

  EXPECT_TRUE(reg.Events().EmitDown(tank, "flash"));
  const std::vector<EntityId> expected = {tank, turret, barrel, shield, moon};
  EXPECT_EQ(visited, expected);
}

TEST(EntityEventsTest, ListenersRemovedOnEntityDestroy) {
  Registry reg;
  const EntityId e1 = reg.CreateEntity();
  int count = 0;
  reg.Events().Subscribe(e1, "boom", [&](EntityEvent&) { ++count; });
  EXPECT_EQ(reg.Events().ListenerCount(e1, "boom"), 1u);
  EXPECT_EQ(reg.Events().TotalListenerCount(), 1u);

  reg.DestroyEntity(e1);
  EXPECT_EQ(reg.Events().ListenerCount(e1, "boom"), 0u);
  EXPECT_EQ(reg.Events().TotalListenerCount(), 0u);

  // Recycled slot gets a new generational ID and must have zero listeners
  const EntityId recycled = reg.CreateEntity();
  EXPECT_NE(recycled, e1);
  reg.Events().EmitTo(recycled, "boom");
  EXPECT_EQ(count, 0);
}

TEST(LuaHierarchyEventTest, LuaOnSelfAndEmitUpInterop) {
  Registry reg;
  engine::scripting::LuaState lua;
  ASSERT_TRUE(lua.IsValid());
  lua.RegisterEngineBindings();
  lua.BindRegistry(&reg);

  const EntityId tank = reg.CreateEntity();
  const EntityId turret = reg.CreateEntity();
  const EntityId barrel = reg.CreateEntity();
  Hierarchy::SetParent(reg, turret, tank);
  Hierarchy::SetParent(reg, barrel, turret);

  std::string err;
  ASSERT_TRUE(lua.LoadEntityScriptString(tank, R"(
    damage_taken = 0
    engine.on_self("hit", function(payload, origin)
      damage_taken = damage_taken + tonumber(payload)
      return true -- consume!
    end)
  )",
                                         &err))
      << err;

  ASSERT_TRUE(lua.LoadEntityScriptString(turret, R"(
    passed_count = 0
    engine.on_self("hit", function(payload, origin)
      passed_count = passed_count + 1
      return false -- let it bubble!
    end)
  )",
                                         &err))
      << err;

  ASSERT_TRUE(lua.LoadEntityScriptString(barrel, R"(
    was_consumed = 0
    function fire()
      if engine.emit_up(entity_id, "hit", "30") then
        was_consumed = 1
      end
    end
  )",
                                         &err))
      << err;

  lua.SetEntityNumber(barrel, "entity_id", static_cast<double>(barrel));
  ASSERT_TRUE(lua.CallEntityFunction(barrel, "fire", &err)) << err;

  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(barrel, "was_consumed"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(turret, "passed_count"), 1.0);
  EXPECT_DOUBLE_EQ(lua.GetEntityNumber(tank, "damage_taken"), 30.0);
  EXPECT_EQ(reg.Events().TotalListenerCount(), 2u);

  // Destroying turret cascades to barrel and unrefs turret's Lua listener & env
  reg.DestroyEntity(turret);
  EXPECT_EQ(reg.Events().TotalListenerCount(), 1u);
  EXPECT_FALSE(lua.CallEntityFunction(barrel, "fire"));
}
