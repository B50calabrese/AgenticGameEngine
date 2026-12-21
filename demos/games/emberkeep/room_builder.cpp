#include "room_builder.h"

#include "engine/assets/asset_manager.h"
#include "engine/ecs/animation_system.h"
#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/lighting_2d_system.h"
#include "engine/ecs/scene_serializer.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/physics/physics_2d.h"
#include "engine/serialization/project_manifest.h"

#include <filesystem>
#include <vector>

namespace emberkeep {

namespace {

constexpr int kRoomW = 24;
constexpr int kRoomH = 16;
constexpr float kTilePx = 32.0f;

std::string RoomSceneRelPath(int room_index) {
  switch (room_index) {
    case 0:
      return "assets/scenes/room_1.scene";
    case 1:
      return "assets/scenes/room_2.scene";
    case 2:
      return "assets/scenes/room_3.scene";
    default:
      return "assets/scenes/boss_arena.scene";
  }
}

std::string RoomTitleForIndex(int room_index) {
  switch (room_index) {
    case 0:
      return "Chamber I: The Ember Threshold";
    case 1:
      return "Chamber II: Flooded Vaults";
    case 2:
      return "Chamber III: Crucible of Ash";
    default:
      return "Sanctum: The Hollow Warden";
  }
}

engine::math::Vector2 TileCenter(int tx, int ty) {
  return {(static_cast<float>(tx) + 0.5f) * kTilePx, (static_cast<float>(ty) + 0.5f) * kTilePx};
}

void CarveBorderWalls(engine::renderer::tilemap::Tilemap* map) {
  for (int y = 0; y < kRoomH; ++y) {
    for (int x = 0; x < kRoomW; ++x) {
      const int checker = ((x * 7 + y * 13) % 5 == 0) ? 1 : (((x + y) % 6 == 0) ? 2 : 0);
      map->SetLayerTile(0, x, y, checker);
      if (x == 0 || y == 0 || x == kRoomW - 1 || y == kRoomH - 1) {
        map->SetLayerTile(1, x, y, 16);
      } else {
        map->SetLayerTile(1, x, y, -1);
      }
      map->SetLayerTile(2, x, y, -1);
    }
  }
}

engine::ecs::EntityId SpawnBrazierEntity(engine::ecs::Registry* reg, const EmberkeepAssets& assets,
                                         engine::ecs::EntityId group_root, int tx, int ty,
                                         bool initially_lit) {
  using namespace engine::ecs;
  const EntityId brazier = reg->CreateEntity();
  reg->AddComponent<TagComponent>(brazier, initially_lit ? "BrazierLit" : "Brazier");
  reg->AddComponent<Transform2DComponent>(brazier,
                                          TileCenter(tx, ty) - engine::math::Vector2(14.0f, 14.0f));
  auto& sp = reg->AddComponent<SpriteComponent>(brazier);
  sp.size = {28.0f, 28.0f};
  sp.pivot = {0.5f, 0.5f};
  if (initially_lit && assets.vfx_ui_tex) {
    sp.texture = assets.vfx_ui_tex;
    sp.clips = assets.vfx_clips;
    sp.current_clip = "brazier_lit";
    if (auto it = sp.clips.find("brazier_lit"); it != sp.clips.end()) {
      sp.animation = it->second;
    }
  } else {
    sp.texture = assets.tiles_tex ? assets.tiles_tex : assets.fallback_tex;
    auto& frame = sp.animation.frames.emplace_back();
    EmberkeepAssets::CellUv(0, 4, 8, 6, &frame.uv_min, &frame.uv_max);
    sp.animation.frame_count = 1;
    sp.animation.loop = false;
  }
  auto& cc = reg->AddComponent<CircleCollider2DComponent>(brazier);
  cc.radius = 14.0f;
  cc.offset = {14.0f, 14.0f};
  cc.is_trigger = true;
  cc.layer = kLayerInteract;
  cc.mask = kLayerPlayer | kLayerEnemy;

  auto& light = reg->AddComponent<engine::ecs::PointLight2DComponent>(brazier);
  light.offset = {14.0f, 14.0f};
  light.color = engine::renderer::draw2d::Color(1.0f, 0.62f, 0.24f, 1.0f);
  light.radius = 210.0f;
  light.intensity = initially_lit ? 1.25f : 0.0f;
  light.falloff = 1.65f;
  light.enabled = initially_lit;

  Hierarchy::SetParent(*reg, brazier, group_root, false);
  return brazier;
}

void SpawnBarrelEntity(engine::ecs::Registry* reg, const EmberkeepAssets& assets, int tx, int ty) {
  using namespace engine::ecs;
  const EntityId barrel = reg->CreateEntity();
  reg->AddComponent<TagComponent>(barrel, "Barrel");
  reg->AddComponent<Transform2DComponent>(barrel,
                                          TileCenter(tx, ty) - engine::math::Vector2(14.0f, 14.0f));
  auto& sp = reg->AddComponent<SpriteComponent>(barrel);
  sp.size = {28.0f, 28.0f};
  sp.texture = assets.tiles_tex ? assets.tiles_tex : assets.fallback_tex;
  sp.color = engine::renderer::draw2d::Color(0.85f, 0.55f, 0.30f, 1.0f);
  auto& f = sp.animation.frames.emplace_back();
  EmberkeepAssets::CellUv(2, 4, 8, 6, &f.uv_min, &f.uv_max);
  sp.animation.frame_count = 1;
  sp.animation.loop = false;

  auto& cc = reg->AddComponent<CircleCollider2DComponent>(barrel);
  cc.radius = 13.0f;
  cc.offset = {14.0f, 14.0f};
  cc.is_trigger = false;
  cc.layer = kLayerInteract | kLayerWorld;
  cc.mask = 0xFFFFFFFFu;
}

void SpawnRelicEntity(engine::ecs::Registry* reg, const EmberkeepAssets& assets,
                      const std::string& tag, int vfx_col, int tx, int ty) {
  using namespace engine::ecs;
  const EntityId relic = reg->CreateEntity();
  reg->AddComponent<TagComponent>(relic, tag);
  reg->AddComponent<Transform2DComponent>(relic,
                                          TileCenter(tx, ty) - engine::math::Vector2(14.0f, 14.0f));
  auto& sp = reg->AddComponent<SpriteComponent>(relic);
  sp.size = {28.0f, 28.0f};
  sp.texture = assets.vfx_ui_tex ? assets.vfx_ui_tex : assets.fallback_tex;
  auto& f = sp.animation.frames.emplace_back();
  EmberkeepAssets::CellUv(vfx_col, 4, 6, 6, &f.uv_min, &f.uv_max);
  sp.animation.frame_count = 1;

  auto& cc = reg->AddComponent<CircleCollider2DComponent>(relic);
  cc.radius = 14.0f;
  cc.offset = {14.0f, 14.0f};
  cc.is_trigger = true;
  cc.layer = kLayerTrigger;
  cc.mask = kLayerPlayer;

  auto& light = reg->AddComponent<engine::ecs::PointLight2DComponent>(relic);
  light.offset = {14.0f, 14.0f};
  light.color = engine::renderer::draw2d::Color(1.0f, 0.85f, 0.35f, 1.0f);
  light.radius = 95.0f;
  light.intensity = 0.85f;
  light.falloff = 1.8f;
}

void SpawnEnemyEntity(engine::ecs::Registry* reg, const EmberkeepAssets& assets,
                      const std::string& tag, const std::string& script_path,
                      const std::string& default_clip, float max_hp, engine::math::Vector2 size,
                      float radius, int tx, int ty) {
  using namespace engine::ecs;
  const EntityId enemy = reg->CreateEntity();
  reg->AddComponent<TagComponent>(enemy, tag);
  reg->AddComponent<Transform2DComponent>(enemy, TileCenter(tx, ty) - size * 0.5f);

  auto& sp = reg->AddComponent<SpriteComponent>(enemy);
  sp.size = size;
  sp.pivot = {0.5f, 0.1f};
  sp.texture = assets.enemies_tex ? assets.enemies_tex : assets.fallback_tex;
  sp.clips = assets.enemy_clips;
  sp.current_clip = default_clip;
  if (auto it = sp.clips.find(default_clip); it != sp.clips.end()) {
    sp.animation = it->second;
  }

  auto& rb = reg->AddComponent<RigidBody2DComponent>(enemy);
  rb.drag = 2.0f;

  auto& cc = reg->AddComponent<CircleCollider2DComponent>(enemy);
  cc.radius = radius;
  cc.offset = size * 0.5f;
  cc.layer = kLayerEnemy;
  cc.mask = kLayerWorld | kLayerPlayer | kLayerEnemy | kLayerTrigger | kLayerInteract;

  auto& hp = reg->AddComponent<HealthComponent>(enemy);
  hp.hp = max_hp;
  hp.max_hp = max_hp;

  auto& sc = reg->AddComponent<ScriptComponent>(enemy);
  sc.script_path = script_path;
}

void PopulateProceduralRoom(int room_index, const EmberkeepAssets& assets,
                            engine::ecs::Registry* reg) {
  using namespace engine::ecs;

  // 1. Tilemap Entity (3 layers + autotiling)
  const EntityId tm_ent = reg->CreateEntity();
  reg->AddComponent<TagComponent>(tm_ent, "DungeonMap");
  reg->AddComponent<Transform2DComponent>(tm_ent, engine::math::Vector2(0.0f, 0.0f));
  auto& tm = reg->AddComponent<TilemapComponent>(tm_ent);
  tm.map.width = kRoomW;
  tm.map.height = kRoomH;
  tm.map.tile_size = kTilePx;
  tm.map.AddLayer("floor", -2.0f, false, 0);
  tm.map.AddLayer("walls_and_hazards", 0.0f, true, -1);
  tm.map.AddLayer("overhead_canopy", 2.0f, false, -1);
  if (assets.tileset.GetTileCount() > 0) {
    tm.map.ApplyTileset(assets.tileset);
  }
  CarveBorderWalls(&tm.map);

  // Room-specific masonry, lava hazards, grates, plates, gates & overhead canopies
  if (room_index == 0) {
    for (int x = 7; x <= 9; ++x) {
      tm.map.SetLayerTile(1, x, 5, 16);
      tm.map.SetLayerTile(1, x, 10, 16);
    }
    tm.map.SetLayerTile(1, 15, 7, 16);
    tm.map.SetLayerTile(1, 15, 8, 16);
    // Dividing gate across doorway at x=19
    for (int y = 2; y <= 13; ++y) {
      if (y == 7 || y == 8) {
        tm.map.SetLayerTile(1, 19, y, 29);  // Closed iron gate opened by pressure plate
      } else {
        tm.map.SetLayerTile(1, 19, y, 16);
      }
    }
    tm.map.SetLayerTile(1, 12, 11, 8);  // Pressure plate
    tm.map.SetLayerTile(1, 11, 3, 10);  // Small lava crack
    tm.map.SetLayerTile(1, 21, 8, 4);   // Exit rune
    tm.map.SetLayerTile(2, 18, 8, 40);
    tm.map.SetLayerTile(2, 19, 8, 41);
    tm.map.SetLayerTile(2, 20, 8, 42);
  } else if (room_index == 1) {
    for (int y = 4; y <= 11; ++y) {
      if (y != 7 && y != 8) {
        tm.map.SetLayerTile(1, 10, y, 11);  // Lava canal
      }
    }
    for (int x = 13; x <= 16; ++x) {
      tm.map.SetLayerTile(1, x, 4, 16);
      tm.map.SetLayerTile(1, x, 11, 16);
    }
    tm.map.SetLayerTile(0, 6, 8, 5);
    tm.map.SetLayerTile(0, 17, 8, 5);
    tm.map.SetLayerTile(1, 21, 8, 4);
    tm.map.SetLayerTile(2, 5, 12, 40);
    tm.map.SetLayerTile(2, 6, 12, 41);
  } else if (room_index == 2) {
    for (int y = 4; y <= 6; ++y) {
      tm.map.SetLayerTile(1, 7, y, 16);
      tm.map.SetLayerTile(1, 16, y, 16);
    }
    for (int y = 9; y <= 11; ++y) {
      tm.map.SetLayerTile(1, 7, y, 16);
      tm.map.SetLayerTile(1, 16, y, 16);
    }
    tm.map.SetLayerTile(1, 11, 8, 10);
    tm.map.SetLayerTile(1, 12, 8, 11);
    tm.map.SetLayerTile(1, 21, 8, 4);
  } else {
    // Boss arena: 4 outer corners as pillars + central rune floor
    tm.map.SetLayerTile(1, 6, 4, 16);
    tm.map.SetLayerTile(1, 17, 4, 16);
    tm.map.SetLayerTile(1, 6, 11, 16);
    tm.map.SetLayerTile(1, 17, 11, 16);
    tm.map.SetLayerTile(0, 12, 8, 6);
    tm.map.SetLayerTile(2, 11, 13, 40);
    tm.map.SetLayerTile(2, 12, 13, 41);
    tm.map.SetLayerTile(2, 13, 13, 42);
  }

  // Apply 4-bit autotiling to wall layer
  if (!assets.tileset.autotile_rules.empty()) {
    engine::renderer::tilemap::ApplyAutotiling(&tm.map, assets.tileset);
  }

  // 2. Hero Hierarchy: Hero -> Lantern, Weapon, Shield
  const EntityId hero = reg->CreateEntity();
  reg->AddComponent<TagComponent>(hero, "Hero");
  reg->AddComponent<Transform2DComponent>(hero,
                                          TileCenter(3, 8) - engine::math::Vector2(20.0f, 20.0f));
  {
    auto& sp = reg->AddComponent<SpriteComponent>(hero);
    sp.size = {40.0f, 40.0f};
    sp.pivot = {0.5f, 0.1f};
    sp.texture = assets.hero_tex ? assets.hero_tex : assets.fallback_tex;
    sp.clips = assets.hero_clips;
    sp.current_clip = "idle";
    if (auto it = sp.clips.find("idle"); it != sp.clips.end()) {
      sp.animation = it->second;
    }
    auto& rb = reg->AddComponent<RigidBody2DComponent>(hero);
    rb.drag = 8.0f;
    auto& cc = reg->AddComponent<CircleCollider2DComponent>(hero);
    cc.radius = 12.0f;
    cc.offset = {20.0f, 16.0f};
    cc.layer = kLayerPlayer;
    cc.mask = kLayerWorld | kLayerEnemy | kLayerTrigger | kLayerInteract;
    auto& hp = reg->AddComponent<HealthComponent>(hero);
    hp.hp = 100.0f;
    hp.max_hp = 100.0f;
  }

  const EntityId lantern = reg->CreateEntity();
  reg->AddComponent<TagComponent>(lantern, "Lantern");
  reg->AddComponent<Transform2DComponent>(lantern, engine::math::Vector2(24.0f, 18.0f));
  {
    auto& light = reg->AddComponent<engine::ecs::PointLight2DComponent>(lantern);
    light.color = engine::renderer::draw2d::Color(1.0f, 0.72f, 0.34f, 1.0f);
    light.radius = 230.0f;
    light.intensity = 1.35f;
    light.falloff = 1.6f;
    Hierarchy::SetParent(*reg, lantern, hero, false);
  }

  const EntityId weapon = reg->CreateEntity();
  reg->AddComponent<TagComponent>(weapon, "Weapon");
  reg->AddComponent<Transform2DComponent>(weapon, engine::math::Vector2(22.0f, 18.0f));
  Hierarchy::SetParent(*reg, weapon, hero, false);

  const EntityId shield = reg->CreateEntity();
  reg->AddComponent<TagComponent>(shield, "Shield");
  reg->AddComponent<Transform2DComponent>(shield, engine::math::Vector2(18.0f, 18.0f));
  Hierarchy::SetParent(*reg, shield, hero, false);

  // 3. Camera2D following Hero clamped to room bounds
  const EntityId cam_ent = reg->CreateEntity();
  reg->AddComponent<TagComponent>(cam_ent, "MainCamera");
  reg->AddComponent<Transform2DComponent>(cam_ent, TileCenter(3, 8));
  {
    auto& cam = reg->AddComponent<engine::ecs::Camera2DComponent>(cam_ent);
    cam.position = TileCenter(3, 8);
    cam.target = hero;
    cam.zoom = 1.45f;
    cam.follow_smoothing = 9.0f;
    cam.deadzone = {20.0f, 15.0f};
    cam.clamp_to_bounds = true;
    cam.bounds_min = {0.0f, 0.0f};
    cam.bounds_max = {static_cast<float>(kRoomW) * kTilePx, static_cast<float>(kRoomH) * kTilePx};
  }

  // 4. BrazierGroup + Room Braziers, Barrels, Plates, Relics & Enemies
  const EntityId brazier_group = reg->CreateEntity();
  reg->AddComponent<TagComponent>(brazier_group, "BrazierGroup");
  reg->AddComponent<Transform2DComponent>(brazier_group, engine::math::Vector2(0.0f, 0.0f));

  if (room_index == 0) {
    SpawnBrazierEntity(reg, assets, brazier_group, 5, 8, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 14, 11, false);
    SpawnBrazierEntity(reg, assets, brazier_group, 14, 4, false);
    SpawnBarrelEntity(reg, assets, 12, 7);
    SpawnBarrelEntity(reg, assets, 13, 7);
    const EntityId plate = reg->CreateEntity();
    reg->AddComponent<TagComponent>(plate, "Plate_0");
    reg->AddComponent<Transform2DComponent>(
        plate, TileCenter(12, 11) - engine::math::Vector2(12.0f, 12.0f));
    auto& pbc = reg->AddComponent<BoxCollider2DComponent>(plate);
    pbc.size = {24.0f, 24.0f};
    pbc.is_trigger = true;
    pbc.layer = kLayerTrigger;
    pbc.mask = kLayerPlayer | kLayerEnemy;
    SpawnRelicEntity(reg, assets, "Relic_Sunstone", 3, 17, 13);
    SpawnEnemyEntity(reg, assets, "Enemy_Slime", "scripts/slime.lua", "slime_hop", 45.0f,
                     {34.0f, 34.0f}, 12.0f, 11, 5);
    SpawnEnemyEntity(reg, assets, "Enemy_Slime", "scripts/slime.lua", "slime_hop", 45.0f,
                     {34.0f, 34.0f}, 12.0f, 16, 8);
  } else if (room_index == 1) {
    SpawnBrazierEntity(reg, assets, brazier_group, 4, 8, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 14, 8, false);
    SpawnBrazierEntity(reg, assets, brazier_group, 19, 12, false);
    SpawnBarrelEntity(reg, assets, 15, 7);
    SpawnBarrelEntity(reg, assets, 15, 8);
    SpawnRelicEntity(reg, assets, "Relic_Cloak", 4, 18, 3);
    SpawnEnemyEntity(reg, assets, "Enemy_Stalker", "scripts/stalker.lua", "stalker_walk", 65.0f,
                     {38.0f, 38.0f}, 13.0f, 14, 6);
    SpawnEnemyEntity(reg, assets, "Enemy_Stalker", "scripts/stalker.lua", "stalker_walk", 65.0f,
                     {38.0f, 38.0f}, 13.0f, 17, 10);
  } else if (room_index == 2) {
    SpawnBrazierEntity(reg, assets, brazier_group, 4, 8, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 10, 12, false);
    SpawnBrazierEntity(reg, assets, brazier_group, 18, 4, false);
    SpawnBarrelEntity(reg, assets, 9, 8);
    SpawnBarrelEntity(reg, assets, 14, 9);
    SpawnRelicEntity(reg, assets, "Relic_Wick", 5, 19, 13);
    SpawnEnemyEntity(reg, assets, "Enemy_Sentinel", "scripts/sentinel.lua", "sentinel_walk", 110.0f,
                     {44.0f, 44.0f}, 15.0f, 12, 5);
    SpawnEnemyEntity(reg, assets, "Enemy_Stalker", "scripts/stalker.lua", "stalker_walk", 70.0f,
                     {38.0f, 38.0f}, 13.0f, 18, 10);
  } else {
    SpawnBrazierEntity(reg, assets, brazier_group, 6, 12, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 17, 12, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 6, 3, true);
    SpawnBrazierEntity(reg, assets, brazier_group, 17, 3, true);
    SpawnBarrelEntity(reg, assets, 9, 8);
    SpawnBarrelEntity(reg, assets, 15, 8);
    SpawnRelicEntity(reg, assets, "Relic_Buckler", 5, 3, 13);
    SpawnEnemyEntity(reg, assets, "Boss_Warden", "scripts/warden_boss.lua", "warden_walk", 280.0f,
                     {56.0f, 56.0f}, 20.0f, 16, 8);
  }
}

RoomHandles HydrateRoomEntities(int room_index, const EmberkeepAssets& assets,
                                const RunState& run_state, engine::ecs::Registry* reg) {
  using namespace engine::ecs;
  RoomHandles handles;
  handles.room_index = room_index;
  handles.room_title = RoomTitleForIndex(room_index);

  // Locate hero, camera, tilemap, brazier_group, and attach gameplay components
  std::vector<EntityId> all_entities;
  reg->GetView<TagComponent>().Each(
      [&](EntityId eid, const TagComponent&) { all_entities.push_back(eid); });

  for (EntityId eid : all_entities) {
    const auto* tag_c = reg->TryGetComponent<TagComponent>(eid);
    if (tag_c == nullptr) {
      continue;
    }
    const std::string& tag = tag_c->tag;

    if (tag == "DungeonMap") {
      handles.tilemap_entity = eid;
      if (auto* tm = reg->TryGetComponent<TilemapComponent>(eid)) {
        if (assets.tileset.GetTileCount() > 0) {
          tm->map.ApplyTileset(assets.tileset);
          if (!assets.tileset.autotile_rules.empty()) {
            engine::renderer::tilemap::ApplyAutotiling(&tm->map, assets.tileset);
          }
        }
        tm->colliders_dirty = true;
        // Collect closed gates
        if (tm->map.layers.size() > 1) {
          for (int y = 0; y < tm->map.height; ++y) {
            for (int x = 0; x < tm->map.width; ++x) {
              if (tm->map.GetLayerTile(1, x, y) == 29) {
                handles.gate_tiles.push_back({x, y});
              }
            }
          }
        }
      }
    } else if (tag == "Hero") {
      handles.hero = eid;
      auto& hs = reg->AddComponent<HeroStateComponent>(eid);
      hs.facing = {1.0f, 0.0f};
      if (auto* hp = reg->TryGetComponent<HealthComponent>(eid)) {
        hp->hp = run_state.hero_hp;
        hp->max_hp = run_state.hero_max_hp;
      }
      if (auto* sp = reg->TryGetComponent<SpriteComponent>(eid)) {
        sp->texture = assets.hero_tex ? assets.hero_tex : assets.fallback_tex;
        sp->clips = assets.hero_clips;
        sp->current_clip = "idle";
        if (auto it = sp->clips.find("idle"); it != sp->clips.end()) {
          sp->animation = it->second;
        }
      }
    } else if (tag == "Lantern") {
      handles.lantern = eid;
      auto& lc = reg->AddComponent<LanternComponent>(eid);
      lc.oil = run_state.lantern_oil;
      lc.max_oil = 100.0f;
      if (!reg->HasComponent<engine::ecs::PointLight2DComponent>(eid)) {
        auto& light = reg->AddComponent<engine::ecs::PointLight2DComponent>(eid);
        light.color = engine::renderer::draw2d::Color(1.0f, 0.72f, 0.34f, 1.0f);
        light.radius = 230.0f;
        light.intensity = 1.35f;
        light.falloff = 1.6f;
      }
    } else if (tag == "Weapon") {
      handles.weapon = eid;
    } else if (tag == "Shield") {
      handles.shield = eid;
    } else if (tag == "MainCamera") {
      handles.camera = eid;
    } else if (tag == "BrazierGroup") {
      handles.brazier_group = eid;
    } else if (tag == "Brazier" || tag == "BrazierLit") {
      const bool lit = (tag == "BrazierLit");
      auto& bc = reg->AddComponent<BrazierComponent>(eid);
      bc.lit = lit;
      auto& light = reg->HasComponent<engine::ecs::PointLight2DComponent>(eid)
                        ? reg->GetComponent<engine::ecs::PointLight2DComponent>(eid)
                        : reg->AddComponent<engine::ecs::PointLight2DComponent>(eid);
      light.offset = {14.0f, 14.0f};
      light.color = engine::renderer::draw2d::Color(1.0f, 0.62f, 0.24f, 1.0f);
      light.radius = 210.0f;
      light.intensity = lit ? 1.25f : 0.0f;
      light.falloff = 1.65f;
      light.enabled = lit;
      if (auto* sp = reg->TryGetComponent<SpriteComponent>(eid)) {
        if (lit) {
          sp->texture = assets.vfx_ui_tex ? assets.vfx_ui_tex : assets.fallback_tex;
          sp->clips = assets.vfx_clips;
          sp->current_clip = "brazier_lit";
          if (auto it = sp->clips.find("brazier_lit"); it != sp->clips.end()) {
            sp->animation = it->second;
          }
        } else {
          sp->texture = assets.tiles_tex ? assets.tiles_tex : assets.fallback_tex;
        }
      }
    } else if (tag == "Barrel") {
      reg->AddComponent<OilBarrelComponent>(eid);
      if (auto* sp = reg->TryGetComponent<SpriteComponent>(eid)) {
        sp->texture = assets.tiles_tex ? assets.tiles_tex : assets.fallback_tex;
      }
    } else if (tag == "Plate_0") {
      auto& pp = reg->AddComponent<PressurePlateComponent>(eid);
      pp.plate_tile_x = 12;
      pp.plate_tile_y = 11;
    } else if (tag.rfind("Relic_", 0) == 0) {
      auto& rp = reg->AddComponent<RelicPickupComponent>(eid);
      if (tag == "Relic_Sunstone") {
        rp.relic_bit = RelicBits::kSunstoneLens;
        rp.display_name = "Sunstone Lens";
        rp.vfx_col = 3;
      } else if (tag == "Relic_Cloak") {
        rp.relic_bit = RelicBits::kMothWingCloak;
        rp.display_name = "Moth Wing Cloak";
        rp.vfx_col = 4;
      } else if (tag == "Relic_Wick") {
        rp.relic_bit = RelicBits::kBrimstoneWick;
        rp.display_name = "Brimstone Wick";
        rp.vfx_col = 0;
      } else {
        rp.relic_bit = RelicBits::kMirrorBuckler;
        rp.display_name = "Mirror Buckler";
        rp.vfx_col = 5;
      }
      if ((run_state.relics & rp.relic_bit) != 0u) {
        reg->QueueDestroy(eid);
      } else if (auto* sp = reg->TryGetComponent<SpriteComponent>(eid)) {
        sp->texture = assets.vfx_ui_tex ? assets.vfx_ui_tex : assets.fallback_tex;
        if (!reg->HasComponent<engine::ecs::PointLight2DComponent>(eid)) {
          auto& light = reg->AddComponent<engine::ecs::PointLight2DComponent>(eid);
          light.offset = {14.0f, 14.0f};
          light.color = engine::renderer::draw2d::Color(1.0f, 0.85f, 0.35f, 1.0f);
          light.radius = 95.0f;
          light.intensity = 0.85f;
          light.falloff = 1.8f;
        }
      }
    } else if (tag.rfind("Enemy_", 0) == 0 || tag == "Boss_Warden") {
      auto& ec = reg->AddComponent<EnemyComponent>(eid);
      if (tag == "Enemy_Slime") {
        ec.kind = EnemyKind::kSlime;
        ec.contact_damage = 12.0f;
      } else if (tag == "Enemy_Stalker") {
        ec.kind = EnemyKind::kStalker;
        ec.contact_damage = 16.0f;
      } else if (tag == "Enemy_Sentinel") {
        ec.kind = EnemyKind::kSentinel;
        ec.contact_damage = 22.0f;
      } else {
        ec.kind = EnemyKind::kWarden;
        ec.contact_damage = 26.0f;
        handles.warden = eid;
      }
      if (auto* rb = reg->TryGetComponent<RigidBody2DComponent>(eid)) {
        rb->drag = 2.0f;
      }
      if (auto* sp = reg->TryGetComponent<SpriteComponent>(eid)) {
        sp->texture = assets.enemies_tex ? assets.enemies_tex : assets.fallback_tex;
        sp->clips = assets.enemy_clips;
        if (auto it = sp->clips.find(sp->current_clip); it != sp->clips.end()) {
          sp->animation = it->second;
        }
      }
      if (auto* sc = reg->TryGetComponent<ScriptComponent>(eid)) {
        sc->initialized = false;
      }
    }
  }

  // Ensure Hierarchy parenting between Hero -> Lantern/Weapon/Shield survived serialization
  if (handles.hero != kNullEntity) {
    if (handles.lantern != kNullEntity) {
      Hierarchy::SetParent(*reg, handles.lantern, handles.hero, false);
    }
    if (handles.weapon != kNullEntity) {
      Hierarchy::SetParent(*reg, handles.weapon, handles.hero, false);
    }
    if (handles.shield != kNullEntity) {
      Hierarchy::SetParent(*reg, handles.shield, handles.hero, false);
    }
  }

  reg->FlushDestroyed();
  TilemapSystem::SyncAllDirtyColliders(*reg);
  TransformHierarchySystem::Update(*reg);
  engine::physics::ResetPhysicsContacts(*reg);
  return handles;
}

}  // namespace

void EnsureSerializedRoomsExist(const EmberkeepAssets& assets) {
  engine::serialization::ProjectManifest manifest;
  manifest.name = "Emberkeep";
  manifest.start_scene = RoomSceneRelPath(0);

  const std::filesystem::path ember_root =
      std::filesystem::path(engine::assets::AssetManager::ResolvePath("demos/games/emberkeep"));

  for (int i = 0; i < 4; ++i) {
    const std::string rel = RoomSceneRelPath(i);
    manifest.scenes.push_back(rel);
    const std::filesystem::path abs_path = ember_root / rel;
    std::filesystem::create_directories(abs_path.parent_path());

    engine::ecs::Registry reg;
    PopulateProceduralRoom(i, assets, &reg);
    engine::ecs::SceneSerializer::Save(abs_path.string(), reg);
  }

  const std::filesystem::path proj_path = ember_root / "assets/project.age";
  std::filesystem::create_directories(proj_path.parent_path());
  manifest.SaveToFile(proj_path.string());
}

RoomHandles LoadEmberkeepRoom(int room_index, const EmberkeepAssets& assets,
                              const RunState& run_state, engine::ecs::Registry* registry) {
  const std::string rel = RoomSceneRelPath(room_index);
  const std::string resolved = engine::assets::AssetManager::ResolvePath(rel);

  bool loaded_from_disk = false;
  if (std::filesystem::exists(resolved)) {
    loaded_from_disk = engine::ecs::SceneSerializer::Load(resolved, *registry);
  }
  if (!loaded_from_disk) {
    PopulateProceduralRoom(room_index, assets, registry);
  }
  return HydrateRoomEntities(room_index, assets, run_state, registry);
}

}  // namespace emberkeep
