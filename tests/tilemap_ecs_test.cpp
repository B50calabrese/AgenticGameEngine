#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/ecs/render_components.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/tilemap/tilemap.h"
#include "engine/ui/rect.h"

#include <type_traits>

#include <gtest/gtest.h>

TEST(TilemapStandaloneTest, HelpersBoundsFillClearAndCoordinateConversion) {
  engine::renderer::tilemap::Tilemap map;
  map.tile_size = 32.0f;
  map.Resize(4, 3, 5);

  EXPECT_TRUE(map.InBounds(0, 0));
  EXPECT_TRUE(map.InBounds(3, 2));
  EXPECT_FALSE(map.InBounds(-1, 0));
  EXPECT_FALSE(map.InBounds(4, 0));
  EXPECT_FALSE(map.InBounds(0, 3));

  int val = -99;
  EXPECT_TRUE(map.TryGetTile(2, 1, &val));
  EXPECT_EQ(val, 5);
  EXPECT_FALSE(map.TryGetTile(99, 1, &val));
  EXPECT_EQ(val, 5);  // Unchanged on out-of-bounds

  map.Fill(2);
  EXPECT_EQ(map.GetTile(1, 1), 2);
  map.Clear();
  EXPECT_EQ(map.GetTile(1, 1), -1);

  const engine::math::Vector2 origin(100.0f, 50.0f);
  int tx = -1;
  int ty = -1;
  EXPECT_TRUE(map.WorldToTile({135.0f, 90.0f}, origin, &tx, &ty));
  EXPECT_EQ(tx, 1);
  EXPECT_EQ(ty, 1);

  const auto cell_origin = map.TileToWorld(tx, ty, origin);
  EXPECT_FLOAT_EQ(cell_origin.x, 132.0f);
  EXPECT_FLOAT_EQ(cell_origin.y, 82.0f);

  EXPECT_FALSE(map.WorldToTile({50.0f, 90.0f}, origin, &tx, &ty));
  EXPECT_LT(tx, 0);

  const auto world_size = map.GetWorldSize();
  EXPECT_FLOAT_EQ(world_size.x, 128.0f);
  EXPECT_FLOAT_EQ(world_size.y, 96.0f);

  // Zero tile_size guards cleanly
  map.tile_size = 0.0f;
  EXPECT_FALSE(map.WorldToTile({135.0f, 90.0f}, origin, &tx, &ty));
}

TEST(TilemapEcsWrapperTest, SyncCollidersResyncAndWorldTransformOrigin) {
  engine::ecs::Registry reg;

  const auto parent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(parent, engine::math::Vector2(100.0f, 50.0f));

  const auto map_ent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(map_ent, engine::math::Vector2(20.0f, 10.0f));
  engine::ecs::Hierarchy::SetParent(reg, map_ent, parent);
  engine::ecs::TransformHierarchySystem::Update(reg);

  auto& tm_comp = reg.AddComponent<engine::ecs::TilemapComponent>(map_ent);
  tm_comp.offset = {4.0f, 6.0f};
  tm_comp.collider_layer = 0x00000004u;
  tm_comp.collider_mask = 0x00000003u;
  tm_comp.map.tile_size = 32.0f;
  tm_comp.map.Resize(4, 2, -1);
  tm_comp.map.solid_tiles.insert(1);
  // Single 4x1 bottom row -> merges to 1 box
  for (int x = 0; x < 4; ++x) {
    tm_comp.map.SetTile(x, 0, 1);
  }

  const std::size_t spawned = engine::ecs::TilemapSystem::SyncAllDirtyColliders(reg);
  EXPECT_EQ(spawned, 1u);
  EXPECT_FALSE(tm_comp.colliders_dirty);
  ASSERT_EQ(tm_comp.baked_collider_entities.size(), 1u);

  const auto col_id = tm_comp.baked_collider_entities[0];
  ASSERT_TRUE(reg.IsAlive(col_id));
  const auto& col_tf = reg.GetComponent<engine::ecs::Transform2DComponent>(col_id);
  const auto& col_bc = reg.GetComponent<engine::ecs::BoxCollider2DComponent>(col_id);
  // Origin = parent(100,50) + child(20,10) + offset(4,6) = (124, 66)
  EXPECT_FLOAT_EQ(col_tf.position.x, 124.0f);
  EXPECT_FLOAT_EQ(col_tf.position.y, 66.0f);
  EXPECT_FLOAT_EQ(col_bc.size.x, 128.0f);
  EXPECT_FLOAT_EQ(col_bc.size.y, 32.0f);
  EXPECT_EQ(col_bc.layer, 0x00000004u);
  EXPECT_EQ(col_bc.mask, 0x00000003u);

  // Add a disconnected solid tile and re-sync -> old collider destroyed, 2 new colliders spawned
  tm_comp.map.SetTile(0, 1, 1);
  const std::size_t resynced = engine::ecs::TilemapSystem::SyncColliders(reg, map_ent);
  EXPECT_EQ(resynced, 2u);
  EXPECT_FALSE(reg.IsAlive(col_id));
  EXPECT_EQ(tm_comp.baked_collider_entities.size(), 2u);

  engine::ecs::TilemapSystem::ClearColliders(reg, map_ent);
  EXPECT_TRUE(tm_comp.baked_collider_entities.empty());
}

TEST(HeaderNamingAliasesTest, EcsForwardingAliasesAndComputeAnchoredRect) {
  static_assert(std::is_same_v<engine::ecs::Camera2DComponent, engine::ecs::Camera2DComponent>);
  static_assert(std::is_same_v<engine::ecs::Camera2DSystem, engine::ecs::Camera2DSystem>);
  static_assert(
      std::is_same_v<engine::ecs::ParticleEmitterComponent, engine::ecs::ParticleEmitterComponent>);
  static_assert(std::is_same_v<engine::ecs::ParticleSystem, engine::ecs::ParticleSystem>);
  static_assert(
      std::is_same_v<engine::ecs::PointLight2DComponent, engine::ecs::PointLight2DComponent>);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  static_assert(std::is_same_v<engine::renderer::tilemap::TilemapComponent,
                               engine::renderer::tilemap::Tilemap>);
#pragma GCC diagnostic pop

  const engine::ui::Rect parent{10.0f, 20.0f, 200.0f, 100.0f};
  const auto r1 =
      engine::ui::ComputeAnchoredRect(parent, engine::ui::Anchor::Center, {40.0f, 20.0f});
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  const auto r2 = engine::ui::AnchorRect(parent, engine::ui::Anchor::Center, {40.0f, 20.0f});
#pragma GCC diagnostic pop
  EXPECT_FLOAT_EQ(r1.x, 90.0f);
  EXPECT_FLOAT_EQ(r1.y, 60.0f);
  EXPECT_FLOAT_EQ(r1.x, r2.x);
  EXPECT_FLOAT_EQ(r1.y, r2.y);
  EXPECT_FLOAT_EQ(r1.width, r2.width);
  EXPECT_FLOAT_EQ(r1.height, r2.height);
}

TEST(TilemapEcsWrapperTest, MultiLayerTriggerSyncAndDirtyFlagGating) {
  engine::ecs::Registry reg;
  const auto map_ent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(map_ent, engine::math::Vector2(0.0f, 0.0f));
  auto& tm = reg.AddComponent<engine::ecs::TilemapComponent>(map_ent);
  tm.collider_layer = 0x2u;
  tm.collider_mask = 0x5u;
  tm.map.tile_size = 16.0f;
  tm.map.Resize(4, 2, -1);
  tm.map.tile_flags[1] = engine::renderer::tilemap::TileFlagBits::kSolid;
  tm.map.tile_flags[2] = engine::renderer::tilemap::TileFlagBits::kTrigger;

  const std::size_t ground = tm.map.AddLayer("ground", 0.0f, true);
  const std::size_t decor = tm.map.AddLayer("decor", 1.0f, false);
  const std::size_t zones = tm.map.AddLayer("zones", 2.0f, true);
  if (auto* zlayer = tm.map.GetLayer(zones)) {
    zlayer->collision_layer = 0x10u;
    zlayer->collision_mask = 0x20u;
  }

  tm.map.SetLayerTile(ground, 0, 0, 1);
  tm.map.SetLayerTile(ground, 1, 0, 1);
  tm.map.SetLayerTile(decor, 2, 0, 1);  // non-collidable layer ignored
  tm.map.SetLayerTile(zones, 3, 1, 2);

  EXPECT_EQ(engine::ecs::TilemapSystem::SyncAllDirtyColliders(reg), 2u);
  EXPECT_FALSE(tm.colliders_dirty);
  // Second call is a strict no-op when clean
  EXPECT_EQ(engine::ecs::TilemapSystem::SyncAllDirtyColliders(reg), 0u);

  ASSERT_EQ(tm.baked_collider_entities.size(), 2u);
  const auto& ground_bc =
      reg.GetComponent<engine::ecs::BoxCollider2DComponent>(tm.baked_collider_entities[0]);
  EXPECT_FALSE(ground_bc.is_trigger);
  EXPECT_EQ(ground_bc.layer, 0x2u);
  EXPECT_EQ(ground_bc.mask, 0x5u);

  const auto& trigger_bc =
      reg.GetComponent<engine::ecs::BoxCollider2DComponent>(tm.baked_collider_entities[1]);
  EXPECT_TRUE(trigger_bc.is_trigger);
  EXPECT_EQ(trigger_bc.layer, 0x10u);
  EXPECT_EQ(trigger_bc.mask, 0x20u);

  engine::ecs::TilemapSystem::ClearColliders(reg, map_ent);
  EXPECT_TRUE(tm.baked_collider_entities.empty());
}

TEST(TilemapEcsWrapperTest, OneWayTileSyncsFlagAndFrustumCullingBoundsClamp) {
  engine::ecs::Registry reg;
  const auto map_ent = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(map_ent);
  auto& tm = reg.AddComponent<engine::ecs::TilemapComponent>(map_ent);
  tm.map.tile_size = 32.0f;
  tm.map.Resize(10, 6, -1);
  tm.map.tile_flags[4] = engine::renderer::tilemap::TileFlagBits::kOneWay;
  tm.map.SetTile(2, 1, 4);
  tm.map.SetTile(3, 1, 4);
  tm.colliders_dirty = true;

  ASSERT_EQ(engine::ecs::TilemapSystem::SyncAllDirtyColliders(reg), 1u);
  const auto& bc =
      reg.GetComponent<engine::ecs::BoxCollider2DComponent>(tm.baked_collider_entities[0]);
  EXPECT_TRUE(bc.is_one_way);
  EXPECT_FALSE(bc.is_trigger);

  engine::ecs::Camera2DComponent cam;
  cam.position = {160.0f, 96.0f};
  cam.viewport_width = 200.0f;
  cam.viewport_height = 100.0f;
  cam.zoom = 2.0f;
  cam.shake_offset = {10.0f, -6.0f};
  const auto bounds = engine::ecs::Camera2DSystem::GetVisibleBounds(cam);
  // center=(170,90), half=(50,25) => [120,65]..[220,115]
  EXPECT_FLOAT_EQ(bounds.min.x, 120.0f);
  EXPECT_FLOAT_EQ(bounds.min.y, 65.0f);
  EXPECT_FLOAT_EQ(bounds.max.x, 220.0f);
  EXPECT_FLOAT_EQ(bounds.max.y, 115.0f);

  const auto range = engine::renderer::tilemap::ComputeVisibleTileRange(tm.map, {0.0f, 0.0f},
                                                                        bounds.min, bounds.max);
  // x: [120/32=3..ceil(220/32)=7), y: [65/32=2..ceil(115/32)=4)
  EXPECT_EQ(range.min_x, 3);
  EXPECT_EQ(range.max_x, 7);
  EXPECT_EQ(range.min_y, 2);
  EXPECT_EQ(range.max_y, 4);
}

TEST(TilemapStandaloneTest, BuildAStarGridFromTilemapRespectsSolidFlags) {
  engine::renderer::tilemap::Tilemap map;
  map.Resize(4, 3, -1);
  map.solid_tiles.insert(1);
  map.tile_flags[2] = engine::renderer::tilemap::TileFlagBits::kOneWay;
  map.SetTile(1, 0, 1);
  map.SetTile(1, 1, 1);
  map.SetTile(2, 1, 2);  // One-way is not full solid barrier for pathfinding

  engine::math::AStarGrid2D nav;
  engine::renderer::tilemap::BuildAStarGridFromTilemap(map, &nav);
  EXPECT_TRUE(nav.IsSolid(1, 0));
  EXPECT_TRUE(nav.IsSolid(1, 1));
  EXPECT_FALSE(nav.IsSolid(2, 1));

  const auto path = nav.FindPath({0, 0}, {3, 0}, false);
  ASSERT_FALSE(path.empty());
  EXPECT_EQ(path.back(), (engine::math::GridCoord{3, 0}));
}
