#include "scenes/dungeon_scene.h"

#include "engine/audio/audio_engine.h"
#include "engine/ecs/animation_system.h"
#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/lighting_2d_system.h"
#include "engine/ecs/particle_system.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/input/input.h"
#include "engine/physics/physics_2d.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/draw2d/render_queue.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/tilemap/tilemap.h"
#include "engine/scripting/script_system.h"
#include "engine/ui/rect.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>
#include <vector>

#include "emberkeep_app.h"

namespace emberkeep {

DungeonScene::DungeonScene(EmberkeepApp* app) : app_(app) {}

DungeonScene::~DungeonScene() {
  CleanupLuaAndRegistry();
}

void DungeonScene::OnEnter() {
  RegisterDevConsoleCommands();

  using engine::input::Input;
  using engine::input::KeyCode;
  Input::ClearActions();
  Input::BindAction("toggle_stats", {KeyCode::F3});
  Input::BindAction("move_left", {KeyCode::A, KeyCode::Left});
  Input::BindAction("move_right", {KeyCode::D, KeyCode::Right});
  Input::BindAction("move_up", {KeyCode::W, KeyCode::Up});
  Input::BindAction("move_down", {KeyCode::S, KeyCode::Down});
  Input::BindAction("attack", {KeyCode::J});
  Input::BindAction("sunbeam", {KeyCode::K});
  Input::BindAction("cinder_orb", {KeyCode::L});
  Input::BindAction("nova_flare", {KeyCode::F});
  Input::BindAction("dash", {KeyCode::Space, KeyCode::LeftShift});
  Input::BindAction("block", {KeyCode::Q, KeyCode::H});
  Input::BindAction("toggle_flame", {KeyCode::Tab});

  debug_draw_.SetEnabled(false);
  LoadRoom(app_->Session().current_room);
}

void DungeonScene::OnExit() {
  CleanupLuaAndRegistry();
}

void DungeonScene::CleanupLuaAndRegistry() {
  if (lua_) {
    lua_->ClearEventListeners();
    lua_->BindRegistry(nullptr);
    lua_.reset();
  }
  registry_.reset();
}

void DungeonScene::RegisterDevConsoleCommands() {
  if (console_commands_registered_) {
    return;
  }
  console_commands_registered_ = true;
  auto& con = app_->Console();

  con.RegisterCommand("god", "Toggle Hero invulnerability",
                      [this](const std::vector<std::string>&) -> std::string {
                        if (!registry_ || !registry_->IsAlive(room_.hero)) {
                          return "No hero active.";
                        }
                        if (auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero)) {
                          hs->god_mode = !hs->god_mode;
                          return std::string("God mode: ") + (hs->god_mode ? "ON" : "OFF");
                        }
                        return "Hero state missing.";
                      });

  con.RegisterCommand(
      "oil", "Set Lantern oil [0..100]",
      [this](const std::vector<std::string>& args) -> std::string {
        float val = 100.0f;
        if (!args.empty()) {
          val = std::clamp(std::stof(args[0]), 0.0f, 100.0f);
        }
        if (registry_ && registry_->IsAlive(room_.lantern)) {
          if (auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern)) {
            lc->oil = val;
          }
        }
        app_->Session().lantern_oil = val;
        return "Lantern oil set.";
      });

  con.RegisterCommand(
      "light_all", "Ignite all room Braziers",
      [this](const std::vector<std::string>&) -> std::string {
        if (!registry_) {
          return "No active room.";
        }
        std::vector<engine::ecs::EntityId> targets;
        registry_->GetView<BrazierComponent>().Each(
            [&](engine::ecs::EntityId eid, BrazierComponent&) { targets.push_back(eid); });
        for (auto eid : targets) {
          IgniteBrazier(eid);
        }
        return "Lit all braziers.";
      });

  con.RegisterCommand(
      "spawn", "Spawn <slime|stalker|sentinel> near Hero",
      [this](const std::vector<std::string>& args) -> std::string {
        if (!registry_ || !registry_->IsAlive(room_.hero)) {
          return "No hero active.";
        }
        const std::string type = args.empty() ? "slime" : args[0];
        const auto* htf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
        const engine::math::Vector2 pos = htf ? (htf->position + engine::math::Vector2(80.0f, 0.0f))
                                              : engine::math::Vector2(200.0f, 200.0f);

        using namespace engine::ecs;
        const EntityId e = registry_->CreateEntity();
        registry_->AddComponent<Transform2DComponent>(e, pos);
        auto& sp = registry_->AddComponent<SpriteComponent>(e);
        sp.size = {36.0f, 36.0f};
        sp.texture =
            app_->Assets().enemies_tex ? app_->Assets().enemies_tex : app_->Assets().fallback_tex;
        sp.clips = app_->Assets().enemy_clips;
        auto& rb = registry_->AddComponent<RigidBody2DComponent>(e);
        rb.drag = 2.0f;
        auto& cc = registry_->AddComponent<CircleCollider2DComponent>(e);
        cc.radius = 13.0f;
        cc.offset = {18.0f, 18.0f};
        cc.layer = kLayerEnemy;
        cc.mask = kLayerWorld | kLayerPlayer | kLayerEnemy | kLayerInteract;
        auto& hp = registry_->AddComponent<HealthComponent>(e);
        auto& ec = registry_->AddComponent<EnemyComponent>(e);
        auto& sc = registry_->AddComponent<ScriptComponent>(e);

        if (type == "stalker") {
          registry_->AddComponent<TagComponent>(e, "Enemy_Stalker");
          sp.current_clip = "stalker_walk";
          hp.hp = hp.max_hp = 65.0f;
          ec.kind = EnemyKind::kStalker;
          sc.script_path = "scripts/stalker.lua";
        } else if (type == "sentinel") {
          registry_->AddComponent<TagComponent>(e, "Enemy_Sentinel");
          sp.current_clip = "sentinel_walk";
          hp.hp = hp.max_hp = 110.0f;
          ec.kind = EnemyKind::kSentinel;
          sc.script_path = "scripts/sentinel.lua";
        } else {
          registry_->AddComponent<TagComponent>(e, "Enemy_Slime");
          sp.current_clip = "slime_hop";
          hp.hp = hp.max_hp = 45.0f;
          ec.kind = EnemyKind::kSlime;
          sc.script_path = "scripts/slime.lua";
        }
        if (auto it = sp.clips.find(sp.current_clip); it != sp.clips.end()) {
          sp.animation = it->second;
        }
        return "Spawned " + type;
      });

  con.RegisterCommand("next_room", "Warp to next dungeon chamber",
                      [this](const std::vector<std::string>&) -> std::string {
                        if (app_->Session().current_room < 3) {
                          LoadRoom(app_->Session().current_room + 1);
                          return "Warped to next room.";
                        }
                        return "Already in Sanctum.";
                      });

  con.RegisterCommand("debug_colliders", "Toggle DebugDraw2D collider overlay",
                      [this](const std::vector<std::string>&) -> std::string {
                        debug_draw_.Toggle();
                        return std::string("Debug colliders: ") +
                               (debug_draw_.IsEnabled() ? "ON" : "OFF");
                      });
}

void DungeonScene::LoadRoom(int room_index) {
  CleanupLuaAndRegistry();

  registry_ = std::make_unique<engine::ecs::Registry>();
  lua_ = std::make_unique<engine::scripting::LuaState>();
  lua_->RegisterEngineBindings();
  lua_->BindRegistry(registry_.get());

  app_->Session().current_room = room_index;
  room_ = LoadEmberkeepRoom(room_index, app_->Assets(), app_->Session(), registry_.get());
  engine::ecs::TransformHierarchySystem::Update(*registry_);

  WireHierarchyAndRoomEvents();
  nav_grid_dirty_ = true;

  banner_tween_.Reset();
  banner_hold_timer_ = 2.4f;
  fading_to_next_room_ = false;
  pending_next_room_ = -1;
}

void DungeonScene::WireHierarchyAndRoomEvents() {
  if (!registry_) {
    return;
  }
  auto& events = registry_->Events();

  // Shield consumes blocked hits before bubbling up to Hero
  if (registry_->IsAlive(room_.shield)) {
    events.Subscribe(room_.shield, "damage", [this](engine::ecs::EntityEvent& ev) {
      if (!registry_->IsAlive(room_.hero)) {
        return;
      }
      const auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
      if (hs != nullptr && hs->is_blocking) {
        ev.consumed = true;
        engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_clang, 0.85f, 1.08f);
        // Mirror Buckler relic emits counter-spark against nearby attackers
        if ((app_->Session().relics & RelicBits::kMirrorBuckler) != 0u) {
          if (const auto* htf =
                  registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero)) {
            const auto hits = engine::physics::OverlapCircle(
                *registry_, htf->position + engine::math::Vector2(20.0f, 16.0f), 58.0f,
                kLayerEnemy);
            for (const auto eid : hits) {
              registry_->Events().EmitTo(eid, "damage", "18");
              registry_->Events().EmitTo(eid, "stun", "");
            }
          }
        }
      }
    });
  }

  // Hero damage handler (receives unblocked hits bubbled from Shield or direct hits)
  if (registry_->IsAlive(room_.hero)) {
    events.Subscribe(room_.hero, "damage", [this](engine::ecs::EntityEvent& ev) {
      auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
      auto* hp = registry_->TryGetComponent<engine::ecs::HealthComponent>(room_.hero);
      if (hs == nullptr || hp == nullptr || hs->god_mode || hs->dying || hs->invuln_timer > 0.0f) {
        return;
      }
      const float dmg = ev.payload.empty() ? 12.0f : std::stof(ev.payload);
      hp->hp = std::max(0.0f, hp->hp - dmg);
      app_->Session().hero_hp = hp->hp;
      hs->invuln_timer = 0.65f;
      hs->flash_timer = 0.16f;
      engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_hit, 0.85f, 0.92f);

      if (auto* cam = registry_->TryGetComponent<engine::ecs::Camera2DComponent>(room_.camera)) {
        cam->AddTrauma(0.42f);
      }

      if (hp->hp <= 0.0f) {
        hs->dying = true;
        hs->dying_timer = 0.95f;
        engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "death", true);
      }
      ev.consumed = true;
    });

    // Animation frame callbacks for Hero cleave & cast
    events.Subscribe(room_.hero, "anim_frame", [this](engine::ecs::EntityEvent& ev) {
      if (ev.payload == "hit_window") {
        PerformMeleeCleave();
      } else if (ev.payload == "cast_release") {
        FireCinderOrb();
      } else if (ev.payload == "footstep") {
        engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_hit, 0.15f, 1.85f);
      }
    });
  }

  // Enemy event wiring (damage, hitflash, dissolve on death, animation slams)
  std::vector<engine::ecs::EntityId> enemy_ids;
  registry_->GetView<EnemyComponent>().Each(
      [&](engine::ecs::EntityId eid, EnemyComponent&) { enemy_ids.push_back(eid); });

  for (const auto eid : enemy_ids) {
    events.Subscribe(eid, "damage", [this, eid](engine::ecs::EntityEvent& ev) {
      auto* ec = registry_->TryGetComponent<EnemyComponent>(eid);
      auto* hp = registry_->TryGetComponent<engine::ecs::HealthComponent>(eid);
      if (ec == nullptr || hp == nullptr || ec->dying) {
        return;
      }
      const float dmg = ev.payload.empty() ? 20.0f : std::stof(ev.payload);
      hp->hp = std::max(0.0f, hp->hp - dmg);
      ec->flash_timer = 0.15f;
      engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_hit, 0.72f,
                                          (ec->kind == EnemyKind::kWarden) ? 0.75f : 1.15f);

      // Boss phase transitions
      if (ec->kind == EnemyKind::kWarden) {
        const float ratio = hp->hp / std::max(1.0f, hp->max_hp);
        if (ec->boss_phase == 1 && ratio <= 0.66f) {
          ec->boss_phase = 2;
          registry_->Events().EmitTo(eid, "enter_phase_2", "");
        } else if (ec->boss_phase == 2 && ratio <= 0.33f) {
          ec->boss_phase = 3;
          registry_->Events().EmitTo(eid, "enter_phase_3", "");
        }
      }

      if (hp->hp <= 0.0f) {
        ec->dying = true;
        ec->death_timer = 0.55f;
        ++app_->Session().enemies_slain;
        registry_->Events().EmitTo(eid, "dying", "");
        if (auto* cc = registry_->TryGetComponent<engine::ecs::CircleCollider2DComponent>(eid)) {
          cc->is_trigger = true;
          cc->layer = 0u;
          cc->mask = 0u;
        }
      }
      ev.consumed = true;
    });

    events.Subscribe(eid, "anim_frame", [this, eid](engine::ecs::EntityEvent& ev) {
      if (ev.payload == "slam_hit" || ev.payload == "warden_sweep_hit" ||
          ev.payload == "warden_slam_hit") {
        const auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(eid);
        if (tf == nullptr) {
          return;
        }
        const float rad = (ev.payload == "warden_slam_hit") ? 96.0f : 68.0f;
        const auto hits = engine::physics::OverlapCircle(
            *registry_, tf->position + engine::math::Vector2(24.0f, 20.0f), rad, kLayerPlayer);
        for (const auto target : hits) {
          if (target == room_.hero && registry_->IsAlive(room_.shield)) {
            registry_->Events().EmitUp(room_.shield, "damage", "22");
          }
        }
      }
    });
  }

  // Brazier ignite & extinguish (including EmitDown from Boss BrazierGroup)
  std::vector<engine::ecs::EntityId> brazier_ids;
  registry_->GetView<BrazierComponent>().Each(
      [&](engine::ecs::EntityId eid, BrazierComponent&) { brazier_ids.push_back(eid); });

  for (const auto bid : brazier_ids) {
    events.Subscribe(bid, "ignite", [this, bid](engine::ecs::EntityEvent&) { IgniteBrazier(bid); });
    events.Subscribe(bid, "extinguish",
                     [this, bid](engine::ecs::EntityEvent&) { ExtinguishBrazier(bid); });
  }

  // Pressure plate trigger_enter -> open iron gate
  std::vector<engine::ecs::EntityId> plate_ids;
  registry_->GetView<PressurePlateComponent>().Each(
      [&](engine::ecs::EntityId eid, PressurePlateComponent&) { plate_ids.push_back(eid); });

  for (const auto pid : plate_ids) {
    events.Subscribe(pid, "trigger_enter", [this, pid](engine::ecs::EntityEvent&) {
      auto* pp = registry_->TryGetComponent<PressurePlateComponent>(pid);
      if (pp == nullptr || pp->activated) {
        return;
      }
      pp->activated = true;
      if (auto* tm =
              registry_->TryGetComponent<engine::ecs::TilemapComponent>(room_.tilemap_entity)) {
        tm->map.SetLayerTile(1, pp->plate_tile_x, pp->plate_tile_y, 9);
        for (const auto& g : room_.gate_tiles) {
          tm->map.SetLayerTile(1, g.tile_x, g.tile_y, 30);
        }
        tm->colliders_dirty = true;
        engine::ecs::TilemapSystem::SyncAllDirtyColliders(*registry_);
        nav_grid_dirty_ = true;
      }
      engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_pickup, 0.85f, 0.85f);
    });
  }
}

void DungeonScene::IgniteBrazier(engine::ecs::EntityId brazier) {
  if (!registry_ || !registry_->IsAlive(brazier)) {
    return;
  }
  auto* bc = registry_->TryGetComponent<BrazierComponent>(brazier);
  if (bc == nullptr || bc->lit) {
    return;
  }
  bc->lit = true;
  ++app_->Session().braziers_lit;
  if (auto* light = registry_->TryGetComponent<engine::ecs::PointLight2DComponent>(brazier)) {
    light->enabled = true;
    light->intensity = 1.25f;
  }
  if (auto* sp = registry_->TryGetComponent<engine::ecs::SpriteComponent>(brazier)) {
    sp->texture =
        app_->Assets().vfx_ui_tex ? app_->Assets().vfx_ui_tex : app_->Assets().fallback_tex;
    sp->clips = app_->Assets().vfx_clips;
    sp->current_clip = "brazier_lit";
    if (auto it = sp->clips.find("brazier_lit"); it != sp->clips.end()) {
      sp->animation = it->second;
    }
  }
  if (auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern)) {
    lc->oil = std::min(lc->max_oil, lc->oil + 18.0f);
    app_->Session().lantern_oil = lc->oil;
  }
  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_ignite, 0.8f, 1.0f);
}

void DungeonScene::ExtinguishBrazier(engine::ecs::EntityId brazier) {
  if (!registry_ || !registry_->IsAlive(brazier)) {
    return;
  }
  auto* bc = registry_->TryGetComponent<BrazierComponent>(brazier);
  if (bc == nullptr || !bc->lit) {
    return;
  }
  bc->lit = false;
  if (auto* light = registry_->TryGetComponent<engine::ecs::PointLight2DComponent>(brazier)) {
    light->enabled = false;
    light->intensity = 0.0f;
  }
  if (auto* sp = registry_->TryGetComponent<engine::ecs::SpriteComponent>(brazier)) {
    sp->texture = app_->Assets().tiles_tex ? app_->Assets().tiles_tex : app_->Assets().fallback_tex;
    sp->clips.clear();
    sp->animation.frames.clear();
    auto& frame = sp->animation.frames.emplace_back();
    EmberkeepAssets::CellUv(0, 4, 8, 6, &frame.uv_min, &frame.uv_max);
    sp->animation.frame_count = 1;
  }
}

void DungeonScene::DetonateBarrel(engine::ecs::EntityId barrel) {
  if (!registry_ || !registry_->IsAlive(barrel)) {
    return;
  }
  auto* ob = registry_->TryGetComponent<OilBarrelComponent>(barrel);
  auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(barrel);
  if (ob == nullptr || tf == nullptr || ob->exploded) {
    return;
  }
  ob->exploded = true;

  const engine::math::Vector2 center = tf->position + engine::math::Vector2(14.0f, 14.0f);
  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_explosion, 0.95f, 0.95f);

  if (auto* cam = registry_->TryGetComponent<engine::ecs::Camera2DComponent>(room_.camera)) {
    cam->AddTrauma(0.55f);
  }

  // Spawn explosion particles
  const engine::ecs::EntityId fx = registry_->CreateEntity();
  registry_->AddComponent<engine::ecs::Transform2DComponent>(fx, center);
  auto& pe = registry_->AddComponent<engine::ecs::ParticleEmitterComponent>(fx);
  pe.config.min_speed = 60.0f;
  pe.config.max_speed = 210.0f;
  pe.config.start_size = 9.0f;
  pe.config.start_color = engine::renderer::draw2d::Color(1.0f, 0.65f, 0.15f, 1.0f);
  pe.config.end_color = engine::renderer::draw2d::Color(0.6f, 0.15f, 0.05f, 0.0f);
  pe.EmitBurst(28);
  registry_->AddComponent<BeamSegmentComponent>(fx).lifetime = 0.55f;

  // Chain detonate nearby barrels, damage enemies, ignite braziers
  const auto nearby = engine::physics::OverlapCircle(*registry_, center, 92.0f,
                                                     kLayerEnemy | kLayerInteract | kLayerPlayer);
  for (const auto hit : nearby) {
    if (hit == barrel) {
      continue;
    }
    if (registry_->HasComponent<OilBarrelComponent>(hit)) {
      if (auto* other = registry_->TryGetComponent<OilBarrelComponent>(hit);
          other != nullptr && !other->exploded) {
        other->pending_chain = true;
        other->trigger_delay = 0.14f;
      }
    } else if (registry_->HasComponent<BrazierComponent>(hit)) {
      IgniteBrazier(hit);
    } else if (registry_->HasComponent<EnemyComponent>(hit)) {
      registry_->Events().EmitTo(hit, "damage", "55");
    } else if (hit == room_.hero && registry_->IsAlive(room_.shield)) {
      registry_->Events().EmitUp(room_.shield, "damage", "18");
    }
  }

  registry_->QueueDestroy(barrel);
  nav_grid_dirty_ = true;
}

void DungeonScene::PerformMeleeCleave() {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  const auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  const auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
  if (tf == nullptr || hs == nullptr) {
    return;
  }

  const engine::math::Vector2 origin = tf->position + engine::math::Vector2(20.0f, 16.0f);
  const engine::math::Vector2 strike_center = origin + hs->facing * 32.0f;
  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_slash, 0.75f, 1.05f);

  const auto hits = engine::physics::OverlapCircle(*registry_, strike_center, 44.0f,
                                                   kLayerEnemy | kLayerInteract);
  for (const auto eid : hits) {
    if (registry_->HasComponent<EnemyComponent>(eid)) {
      registry_->Events().EmitTo(eid, "damage", "26");
    } else if (registry_->HasComponent<OilBarrelComponent>(eid)) {
      DetonateBarrel(eid);
    }
  }
}

void DungeonScene::FireSunbeam() {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
  auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern);
  if (hs == nullptr || tf == nullptr || lc == nullptr || lc->oil < 8.0f) {
    return;
  }
  lc->oil = std::max(0.0f, lc->oil - 8.0f);
  app_->Session().lantern_oil = lc->oil;
  hs->sunbeam_cooldown = 0.55f;

  const bool has_lens = (app_->Session().relics & RelicBits::kSunstoneLens) != 0u;
  const float max_dist = has_lens ? 360.0f : 250.0f;
  const std::string dmg = has_lens ? "44" : "30";

  const engine::math::Vector2 origin = tf->position + engine::math::Vector2(20.0f, 18.0f);
  const auto hit =
      engine::physics::Raycast2D(*registry_, origin, hs->facing, max_dist,
                                 kLayerWorld | kLayerEnemy | kLayerInteract, room_.hero);
  const float beam_len = hit.hit ? hit.distance : max_dist;

  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_cast, 0.8f, 1.25f);
  engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "cast", true);

  // Spawn visual beam segments along ray
  const int segments = std::max(1, static_cast<int>(beam_len / 28.0f));
  for (int i = 1; i <= segments; ++i) {
    const engine::math::Vector2 pt = origin + hs->facing * (static_cast<float>(i) * 26.0f);
    const auto seg = registry_->CreateEntity();
    registry_->AddComponent<engine::ecs::Transform2DComponent>(
        seg, pt - engine::math::Vector2(14.0f, 14.0f));
    auto& sp = registry_->AddComponent<engine::ecs::SpriteComponent>(seg);
    sp.size = {28.0f, 28.0f};
    sp.texture =
        app_->Assets().vfx_ui_tex ? app_->Assets().vfx_ui_tex : app_->Assets().fallback_tex;
    sp.color = engine::renderer::draw2d::Color(1.0f, 0.88f, 0.35f, 0.95f);
    if (auto it = app_->Assets().vfx_clips.find("sunbeam"); it != app_->Assets().vfx_clips.end()) {
      sp.animation = it->second;
    }
    registry_->AddComponent<BeamSegmentComponent>(seg).lifetime = 0.18f;
  }

  if (hit.hit) {
    if (registry_->HasComponent<BrazierComponent>(hit.entity)) {
      IgniteBrazier(hit.entity);
    } else if (registry_->HasComponent<OilBarrelComponent>(hit.entity)) {
      DetonateBarrel(hit.entity);
    } else if (registry_->HasComponent<EnemyComponent>(hit.entity)) {
      registry_->Events().EmitTo(hit.entity, "damage", dmg);
    }
  }
}

void DungeonScene::FireCinderOrb() {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  const auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
  const auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern);
  if (hs == nullptr || tf == nullptr || lc == nullptr || lc->oil < 6.0f) {
    return;
  }
  lc->oil = std::max(0.0f, lc->oil - 6.0f);
  app_->Session().lantern_oil = lc->oil;

  const engine::math::Vector2 origin =
      tf->position + engine::math::Vector2(12.0f, 12.0f) + hs->facing * 18.0f;
  const auto orb = registry_->CreateEntity();
  registry_->AddComponent<engine::ecs::TagComponent>(orb, "CinderOrb");
  registry_->AddComponent<engine::ecs::Transform2DComponent>(orb, origin);
  auto& sp = registry_->AddComponent<engine::ecs::SpriteComponent>(orb);
  sp.size = {24.0f, 24.0f};
  sp.texture = app_->Assets().vfx_ui_tex ? app_->Assets().vfx_ui_tex : app_->Assets().fallback_tex;
  sp.clips = app_->Assets().vfx_clips;
  sp.current_clip = "cinder_orb";
  if (auto it = sp.clips.find("cinder_orb"); it != sp.clips.end()) {
    sp.animation = it->second;
  }
  auto& light = registry_->AddComponent<engine::ecs::PointLight2DComponent>(orb);
  light.offset = {12.0f, 12.0f};
  light.color = engine::renderer::draw2d::Color(1.0f, 0.56f, 0.16f, 1.0f);
  light.radius = 120.0f;
  light.intensity = 1.15f;

  auto& proj = registry_->AddComponent<ProjectileComponent>(orb);
  proj.velocity = hs->facing * 290.0f;
  proj.damage = 28.0f;
  proj.lifetime = 1.4f;
  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_cast, 0.7f, 0.95f);
}

void DungeonScene::TriggerNovaFlare() {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
  const auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern);
  if (hs == nullptr || tf == nullptr || lc == nullptr || lc->oil < 16.0f) {
    return;
  }
  lc->oil = std::max(0.0f, lc->oil - 16.0f);
  app_->Session().lantern_oil = lc->oil;
  hs->nova_cooldown = 1.4f;

  const engine::math::Vector2 center = tf->position + engine::math::Vector2(20.0f, 16.0f);
  engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_ignite, 0.9f, 0.8f);
  if (auto* cam = registry_->TryGetComponent<engine::ecs::Camera2DComponent>(room_.camera)) {
    cam->AddTrauma(0.35f);
  }

  const auto fx = registry_->CreateEntity();
  registry_->AddComponent<engine::ecs::Transform2DComponent>(fx, center);
  auto& pe = registry_->AddComponent<engine::ecs::ParticleEmitterComponent>(fx);
  pe.config.min_speed = 90.0f;
  pe.config.max_speed = 240.0f;
  pe.config.start_size = 10.0f;
  pe.EmitBurst(36);
  registry_->AddComponent<BeamSegmentComponent>(fx).lifetime = 0.45f;

  const auto hits =
      engine::physics::OverlapCircle(*registry_, center, 150.0f, kLayerEnemy | kLayerInteract);
  for (const auto eid : hits) {
    if (registry_->HasComponent<BrazierComponent>(eid)) {
      IgniteBrazier(eid);
    } else if (registry_->HasComponent<OilBarrelComponent>(eid)) {
      DetonateBarrel(eid);
    } else if (registry_->HasComponent<EnemyComponent>(eid)) {
      registry_->Events().EmitTo(eid, "stun", "");
      registry_->Events().EmitTo(eid, "damage", "20");
    }
  }
}

void DungeonScene::UpdateHeroControls(float dt) {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  auto* hs = registry_->TryGetComponent<HeroStateComponent>(room_.hero);
  auto* rb = registry_->TryGetComponent<engine::ecs::RigidBody2DComponent>(room_.hero);
  auto* sp = registry_->TryGetComponent<engine::ecs::SpriteComponent>(room_.hero);
  auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern);
  if (hs == nullptr || rb == nullptr || sp == nullptr) {
    return;
  }

  hs->dash_cooldown = std::max(0.0f, hs->dash_cooldown - dt);
  hs->attack_cooldown = std::max(0.0f, hs->attack_cooldown - dt);
  hs->nova_cooldown = std::max(0.0f, hs->nova_cooldown - dt);
  hs->sunbeam_cooldown = std::max(0.0f, hs->sunbeam_cooldown - dt);
  hs->orb_cooldown = std::max(0.0f, hs->orb_cooldown - dt);
  hs->invuln_timer = std::max(0.0f, hs->invuln_timer - dt);
  hs->flash_timer = std::max(0.0f, hs->flash_timer - dt);

  if (hs->dying) {
    rb->velocity = {0.0f, 0.0f};
    hs->dying_timer -= dt;
    if (hs->dying_timer <= 0.0f) {
      app_->Session().defeated = true;
      app_->SwitchScene("result");
    }
    return;
  }

  using engine::input::Input;
  if (Input::IsActionJustPressed("toggle_flame") && lc != nullptr) {
    lc->bright_mode = !lc->bright_mode;
  }

  if (lc != nullptr) {
    float drain = lc->bright_mode ? 2.6f : 0.65f;
    if ((app_->Session().relics & RelicBits::kBrimstoneWick) != 0u) {
      drain *= 0.55f;
    }
    lc->oil = std::max(0.0f, lc->oil - drain * dt);
    app_->Session().lantern_oil = lc->oil;
    if (auto* light =
            registry_->TryGetComponent<engine::ecs::PointLight2DComponent>(room_.lantern)) {
      const float oil_ratio = lc->oil / std::max(1.0f, lc->max_oil);
      const float base_r = lc->bright_mode ? 290.0f : 185.0f;
      light->radius = base_r * (0.45f + 0.55f * oil_ratio);
      light->intensity = (lc->bright_mode ? 1.55f : 1.05f) * (lc->oil > 0.0f ? 1.0f : 0.45f);
      light->falloff = 1.35f;
    }
  }

  hs->is_blocking = Input::IsActionPressed("block");

  engine::math::Vector2 move(0.0f, 0.0f);
  if (Input::IsActionPressed("move_left")) {
    move.x -= 1.0f;
  }
  if (Input::IsActionPressed("move_right")) {
    move.x += 1.0f;
  }
  if (Input::IsActionPressed("move_up")) {
    move.y += 1.0f;
  }
  if (Input::IsActionPressed("move_down")) {
    move.y -= 1.0f;
  }

  const float len = std::sqrt(move.x * move.x + move.y * move.y);
  if (len > 0.0f) {
    hs->facing = {move.x / len, move.y / len};
    if (hs->facing.x < -0.1f) {
      sp->flip_x = true;
    } else if (hs->facing.x > 0.1f) {
      sp->flip_x = false;
    }
  }

  if (hs->is_dashing) {
    hs->dash_timer -= dt;
    if (hs->dash_timer <= 0.0f) {
      hs->is_dashing = false;
    }
  } else {
    if (Input::IsActionJustPressed("dash") && hs->dash_cooldown <= 0.0f) {
      hs->is_dashing = true;
      hs->dash_timer = 0.18f;
      hs->invuln_timer = 0.22f;
      hs->dash_cooldown =
          ((app_->Session().relics & RelicBits::kMothWingCloak) != 0u) ? 0.50f : 0.90f;
      rb->velocity = hs->facing * 350.0f;
      engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "dash", true);
    } else {
      const float move_speed = hs->is_blocking ? 75.0f : 148.0f;
      rb->velocity = (len > 0.0f) ? (hs->facing * move_speed) : engine::math::Vector2{0.0f, 0.0f};
    }
  }

  // Attacks & Lantern spells (skip while blocking)
  if (!hs->is_blocking && !hs->is_dashing) {
    const bool click_atk = !app_->Console().IsOpen() &&
                           Input::IsMouseButtonPressed(engine::input::MouseButton::Left) &&
                           hs->attack_cooldown <= 0.0f;
    if ((Input::IsActionJustPressed("attack") || click_atk) && hs->attack_cooldown <= 0.0f) {
      hs->attack_cooldown = 0.42f;
      engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "attack", true);
    } else if (Input::IsActionJustPressed("sunbeam") && hs->sunbeam_cooldown <= 0.0f) {
      FireSunbeam();
    } else if (Input::IsActionJustPressed("cinder_orb") && hs->orb_cooldown <= 0.0f) {
      hs->orb_cooldown = 0.45f;
      engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "cast", true);
    } else if (Input::IsActionJustPressed("nova_flare") && hs->nova_cooldown <= 0.0f) {
      TriggerNovaFlare();
    }
  }

  // Idle / Run / Block clip transitions
  const std::string cur = sp->current_clip;
  if (hs->is_blocking) {
    engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, "block");
  } else if (cur != "attack" && cur != "cast" && cur != "dash" && cur != "death") {
    engine::ecs::AnimationSystem::PlayClip(*registry_, room_.hero, len > 0.0f ? "run" : "idle");
  }
}

void DungeonScene::UpdateProjectilesAndBeams(float dt) {
  if (!registry_) {
    return;
  }

  // Pending barrel chain detonations
  std::vector<engine::ecs::EntityId> chain_barrels;
  registry_->GetView<OilBarrelComponent>().Each(
      [&](engine::ecs::EntityId eid, OilBarrelComponent& ob) {
        if (ob.pending_chain && !ob.exploded) {
          ob.trigger_delay -= dt;
          if (ob.trigger_delay <= 0.0f) {
            chain_barrels.push_back(eid);
          }
        }
      });
  for (const auto bid : chain_barrels) {
    DetonateBarrel(bid);
  }

  // Beam & burst FX lifetimes
  registry_->GetView<BeamSegmentComponent>().Each(
      [&](engine::ecs::EntityId eid, BeamSegmentComponent& bs) {
        bs.lifetime -= dt;
        if (bs.lifetime <= 0.0f) {
          registry_->QueueDestroy(eid);
        }
      });

  // Cinder Orbs
  std::vector<engine::ecs::EntityId> orbs;
  registry_->GetView<ProjectileComponent>().Each(
      [&](engine::ecs::EntityId eid, ProjectileComponent&) { orbs.push_back(eid); });

  for (const auto oid : orbs) {
    auto* proj = registry_->TryGetComponent<ProjectileComponent>(oid);
    auto* tf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(oid);
    if (proj == nullptr || tf == nullptr) {
      continue;
    }
    tf->position += proj->velocity * dt;
    proj->lifetime -= dt;
    if (proj->lifetime <= 0.0f) {
      registry_->QueueDestroy(oid);
      continue;
    }
    const engine::math::Vector2 center = tf->position + engine::math::Vector2(12.0f, 12.0f);
    const auto hits = engine::physics::OverlapCircle(*registry_, center, 13.0f,
                                                     kLayerWorld | kLayerEnemy | kLayerInteract);
    bool consumed = false;
    for (const auto hit : hits) {
      if (hit == room_.hero) {
        continue;
      }
      if (registry_->HasComponent<BrazierComponent>(hit)) {
        IgniteBrazier(hit);
      } else if (registry_->HasComponent<OilBarrelComponent>(hit)) {
        DetonateBarrel(hit);
        consumed = true;
        break;
      } else if (registry_->HasComponent<EnemyComponent>(hit)) {
        registry_->Events().EmitTo(hit, "damage", std::to_string(static_cast<int>(proj->damage)));
        consumed = true;
        break;
      } else {
        // Wall or static blocker
        consumed = true;
        break;
      }
    }
    if (consumed) {
      registry_->QueueDestroy(oid);
    }
  }
}

void DungeonScene::UpdateHazardsAndRoomClear(float dt) {
  if (!registry_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  const auto* htf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  if (htf == nullptr) {
    return;
  }
  const engine::math::Vector2 hero_center = htf->position + engine::math::Vector2(20.0f, 16.0f);

  // Enemy flash / dissolve / contact damage
  registry_->GetView<EnemyComponent>().Each([&](engine::ecs::EntityId eid, EnemyComponent& ec) {
    ec.flash_timer = std::max(0.0f, ec.flash_timer - dt);
    if (ec.dying) {
      ec.death_timer -= dt;
      if (ec.death_timer <= 0.0f) {
        registry_->QueueDestroy(eid);
      }
      return;
    }
    ec.attack_cooldown = std::max(0.0f, ec.attack_cooldown - dt);
    const auto* etf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(eid);
    const auto* sp = registry_->TryGetComponent<engine::ecs::SpriteComponent>(eid);
    if (etf != nullptr && sp != nullptr && ec.attack_cooldown <= 0.0f) {
      const engine::math::Vector2 ec_center = etf->position + sp->size * 0.5f;
      const engine::math::Vector2 d = hero_center - ec_center;
      const float dist_sq = d.x * d.x + d.y * d.y;
      const float hit_r = (ec.kind == EnemyKind::kWarden) ? 40.0f : 28.0f;
      if (dist_sq <= hit_r * hit_r && registry_->IsAlive(room_.shield)) {
        ec.attack_cooldown = 0.9f;
        registry_->Events().EmitUp(room_.shield, "damage",
                                   std::to_string(static_cast<int>(ec.contact_damage)));
      }
    }
  });

  // Relic pickups
  std::vector<engine::ecs::EntityId> relics;
  registry_->GetView<RelicPickupComponent>().Each(
      [&](engine::ecs::EntityId eid, RelicPickupComponent&) { relics.push_back(eid); });
  for (const auto rid : relics) {
    const auto* rtf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(rid);
    const auto* rp = registry_->TryGetComponent<RelicPickupComponent>(rid);
    if (rtf == nullptr || rp == nullptr) {
      continue;
    }
    const engine::math::Vector2 d =
        hero_center - (rtf->position + engine::math::Vector2(14.0f, 14.0f));
    if (d.x * d.x + d.y * d.y < 28.0f * 28.0f) {
      app_->Session().relics |= rp->relic_bit;
      engine::audio::AudioEngine::PlaySfx(app_->Assets().sfx_pickup, 0.9f, 1.1f);
      registry_->QueueDestroy(rid);
    }
  }

  // Tile hazards (lava) and exit rune check
  hazard_tick_timer_ = std::max(0.0f, hazard_tick_timer_ - dt);
  if (const auto* tm =
          registry_->TryGetComponent<engine::ecs::TilemapComponent>(room_.tilemap_entity)) {
    int tile_x = 0;
    int tile_y = 0;
    if (tm->map.WorldToTile(hero_center, {0.0f, 0.0f}, &tile_x, &tile_y) &&
        tm->map.layers.size() > 1) {
      const int tid = tm->map.GetLayerTile(1, tile_x, tile_y);
      const std::uint32_t flags = tm->map.GetTileFlags(tid);
      if ((flags & engine::renderer::tilemap::TileFlagBits::kHazard) != 0u &&
          hazard_tick_timer_ <= 0.0f) {
        hazard_tick_timer_ = 0.55f;
        registry_->Events().EmitTo(room_.hero, "damage", "10");
      }
      // Exit rune tile (4) unlocks once room enemies are cleared
      if (tid == 4 && !fading_to_next_room_ && room_.room_index < 3) {
        int living_enemies = 0;
        registry_->GetView<EnemyComponent>().Each(
            [&](engine::ecs::EntityId, const EnemyComponent& ec) {
              if (!ec.dying) {
                ++living_enemies;
              }
            });
        if (living_enemies == 0) {
          fading_to_next_room_ = true;
          fade_timer_ = 0.35f;
          pending_next_room_ = room_.room_index + 1;
          app_->PostFx().SetPassEnabled(app_->FadePass(), true);
        }
      }
    }
  }

  // Boss Arena victory condition
  if (room_.room_index == 3 && !app_->Session().victory) {
    const auto* w_ec = registry_->TryGetComponent<EnemyComponent>(room_.warden);
    if (room_.warden == engine::ecs::kNullEntity || !registry_->IsAlive(room_.warden) ||
        (w_ec != nullptr && w_ec->dying && w_ec->death_timer <= 0.05f)) {
      app_->Session().victory = true;
      app_->SwitchScene("result");
    }
  }
}

void DungeonScene::OnFixedUpdate(engine::core::Timestep fixed_dt) {
  if (!registry_ || app_->Console().IsOpen()) {
    return;
  }
  if (fading_to_next_room_) {
    return;
  }

  UpdateHeroControls(fixed_dt.GetSeconds());
  engine::physics::StepPhysics2D(*registry_, fixed_dt.GetSeconds());
  engine::ecs::TransformHierarchySystem::Update(*registry_);
  registry_->FlushDestroyed();
}

void DungeonScene::OnUpdate(engine::core::Timestep dt) {
  const float raw_dt = dt.GetSeconds();
  app_->Console().Update();

  banner_tween_.Update(raw_dt);
  if (banner_hold_timer_ > 0.0f) {
    banner_hold_timer_ = std::max(0.0f, banner_hold_timer_ - raw_dt);
  }

  if (fading_to_next_room_) {
    fade_timer_ -= raw_dt;
    const float progress = std::clamp(1.0f - fade_timer_ / 0.35f, 0.0f, 1.0f);
    if (auto* pass = app_->PostFx().GetPass(app_->FadePass()); pass && pass->material) {
      pass->material->SetFloat("u_Progress", progress);
    }
    if (fade_timer_ <= 0.0f) {
      app_->PostFx().SetPassEnabled(app_->FadePass(), false);
      LoadRoom(pending_next_room_);
    }
    return;
  }

  if (!registry_ || app_->Console().IsOpen()) {
    return;
  }

  if (lua_) {
    UpdateEnemyNavigation();
    engine::scripting::ScriptSystem::Update(*registry_, *lua_, raw_dt);
    UpdateEnemyFacing();
  }

  engine::ecs::AnimationSystem::Update(*registry_, raw_dt);
  engine::ecs::ParticleSystem::Update(*registry_, raw_dt);
  UpdateProjectilesAndBeams(raw_dt);
  UpdateHazardsAndRoomClear(raw_dt);
  registry_->FlushDestroyed();

  if (const auto* htf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero)) {
    engine::audio::AudioEngine::SetListenerPosition(htf->position.x, htf->position.y);
  }
  engine::ecs::Camera2DSystem::Update(*registry_, raw_dt);
}

void DungeonScene::RebuildNavGrid() {
  if (!registry_) {
    return;
  }
  const auto* tm = registry_->TryGetComponent<engine::ecs::TilemapComponent>(room_.tilemap_entity);
  if (tm == nullptr) {
    nav_grid_dirty_ = false;
    return;
  }
  engine::renderer::tilemap::BuildAStarGridFromTilemap(tm->map, &nav_grid_);

  if (tm->map.layers.size() > 1) {
    for (int y = 0; y < tm->map.height; ++y) {
      for (int x = 0; x < tm->map.width; ++x) {
        const int tid = tm->map.GetLayerTile(1, x, y);
        if ((tm->map.GetTileFlags(tid) & engine::renderer::tilemap::TileFlagBits::kHazard) != 0u) {
          nav_grid_.SetWeight(x, y, 8.0f);
        }
      }
    }
  }

  registry_->GetView<engine::ecs::Transform2DComponent, OilBarrelComponent>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
          const OilBarrelComponent& ob) {
        if (ob.exploded) {
          return;
        }
        int bx = 0;
        int by = 0;
        if (tm->map.WorldToTile(tf.position + engine::math::Vector2(14.0f, 14.0f), {0.0f, 0.0f},
                                &bx, &by)) {
          nav_grid_.SetSolid(bx, by, true);
        }
      });

  nav_grid_dirty_ = false;
}

void DungeonScene::UpdateEnemyNavigation() {
  if (!registry_ || !lua_ || !registry_->IsAlive(room_.hero)) {
    return;
  }
  if (nav_grid_dirty_) {
    RebuildNavGrid();
  }
  const auto* tm = registry_->TryGetComponent<engine::ecs::TilemapComponent>(room_.tilemap_entity);
  const auto* htf = registry_->TryGetComponent<engine::ecs::Transform2DComponent>(room_.hero);
  const auto* hsp = registry_->TryGetComponent<engine::ecs::SpriteComponent>(room_.hero);
  if (tm == nullptr || htf == nullptr || hsp == nullptr) {
    return;
  }

  const engine::math::Vector2 hero_center = htf->position + hsp->size * 0.5f;
  int gx = 0;
  int gy = 0;
  const bool hero_in_grid = tm->map.WorldToTile(hero_center, {0.0f, 0.0f}, &gx, &gy);
  const float ts = tm->map.tile_size;

  registry_
      ->GetView<EnemyComponent, engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent,
                engine::ecs::ScriptComponent>()
      .Each([&](engine::ecs::EntityId eid, const EnemyComponent& ec,
                const engine::ecs::Transform2DComponent& tf, const engine::ecs::SpriteComponent& sp,
                const engine::ecs::ScriptComponent&) {
        if (ec.dying) {
          return;
        }
        const engine::math::Vector2 enemy_center = tf.position + sp.size * 0.5f;
        const float hdx = hero_center.x - enemy_center.x;
        const float hdy = hero_center.y - enemy_center.y;
        const float hero_dist = std::sqrt(hdx * hdx + hdy * hdy);

        engine::math::Vector2 target = hero_center;
        bool has_path = false;
        int sx = 0;
        int sy = 0;
        if (hero_in_grid && tm->map.WorldToTile(enemy_center, {0.0f, 0.0f}, &sx, &sy)) {
          const auto path = nav_grid_.FindPath({sx, sy}, {gx, gy}, true, false);
          if (path.size() >= 2) {
            target = {(static_cast<float>(path[1].x) + 0.5f) * ts,
                      (static_cast<float>(path[1].y) + 0.5f) * ts};
            has_path = true;
          }
        }

        const float dx = target.x - enemy_center.x;
        const float dy = target.y - enemy_center.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        const float nx = (len > 1e-4f) ? (dx / len) : 0.0f;
        const float ny = (len > 1e-4f) ? (dy / len) : 0.0f;

        lua_->SetEntityNumber(eid, "nav_dir_x", static_cast<double>(nx));
        lua_->SetEntityNumber(eid, "nav_dir_y", static_cast<double>(ny));
        lua_->SetEntityNumber(eid, "hero_dist", static_cast<double>(hero_dist));
        lua_->SetEntityNumber(eid, "has_nav_path", has_path ? 1.0 : 0.0);
      });
}

void DungeonScene::UpdateEnemyFacing() {
  if (!registry_) {
    return;
  }
  registry_
      ->GetView<EnemyComponent, engine::ecs::RigidBody2DComponent, engine::ecs::SpriteComponent>()
      .Each([&](engine::ecs::EntityId, const EnemyComponent& ec,
                const engine::ecs::RigidBody2DComponent& rb, engine::ecs::SpriteComponent& sp) {
        if (ec.dying) {
          return;
        }
        if (rb.velocity.x < -6.0f) {
          sp.flip_x = true;
        } else if (rb.velocity.x > 6.0f) {
          sp.flip_x = false;
        }
      });
}

void DungeonScene::RenderEntitiesYSorted() {
  if (!registry_) {
    return;
  }

  draw_scratch_.clear();

  registry_->GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::SpriteComponent& sp) {
        DrawEntry entry;
        entry.pos = tf.position;
        entry.size = {sp.size.x * tf.scale.x, sp.size.y * tf.scale.y};
        entry.tex = sp.texture ? sp.texture : app_->Assets().fallback_tex;
        entry.params.tint = sp.color;
        entry.params.flip_x = sp.flip_x;
        entry.params.flip_y = sp.flip_y;
        entry.params.rotation_radians = tf.rotation_radians;
        sp.animation.GetFrameUVs(&entry.params.uv_min, &entry.params.uv_max);
        entry.y_sort = tf.position.y;

        if (eid == room_.hero) {
          if (const auto* hs = registry_->TryGetComponent<HeroStateComponent>(eid);
              hs != nullptr && hs->flash_timer > 0.0f) {
            entry.mat = app_->Assets().hit_flash_mat;
          }
        } else if (const auto* ec = registry_->TryGetComponent<EnemyComponent>(eid)) {
          if (ec->dying) {
            entry.mat = app_->Assets().dissolve_mat;
          } else if (ec->flash_timer > 0.0f) {
            entry.mat = app_->Assets().hit_flash_mat;
          }
        }

        draw_scratch_.push_back(std::move(entry));
      });

  std::stable_sort(draw_scratch_.begin(), draw_scratch_.end(),
                   [](const DrawEntry& a, const DrawEntry& b) { return a.y_sort > b.y_sort; });

  const engine::renderer::draw2d::Material2D* active_mat = nullptr;
  for (const auto& d : draw_scratch_) {
    if (d.mat.get() != active_mat) {
      engine::renderer::draw2d::PrimitiveRenderer::SetMaterial(d.mat);
      active_mat = d.mat.get();
    }
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(d.pos, d.size, d.tex, d.params);
  }
  if (active_mat != nullptr) {
    engine::renderer::draw2d::PrimitiveRenderer::ResetMaterial();
  }
}

void DungeonScene::RenderHudAndOverlays(float w, float h) {
  auto& ui = app_->Ui();
  const auto& assets = app_->Assets();
  const auto& run = app_->Session();

  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(w, h, false);
  ui.BeginFrame(engine::input::Input::GetMousePositionBottomLeft(h));

  // Top-left Player Status panel
  const engine::ui::Rect hud_panel{14.0f, h - 102.0f, 300.0f, 88.0f};
  ui.Panel(hud_panel, engine::renderer::draw2d::Color(0.06f, 0.06f, 0.09f, 0.80f),
           engine::renderer::draw2d::Color(0.55f, 0.42f, 0.24f, 0.9f), 1.5f);

  ui.Label(app_->Prefs().hero_name + "  [" + std::to_string(room_.room_index + 1) + "/4]",
           {hud_panel.x + 12.0f, hud_panel.y + 62.0f}, assets.ui_font);

  ui.Label("HP", {hud_panel.x + 12.0f, hud_panel.y + 38.0f}, assets.ui_font,
           engine::renderer::draw2d::Color(0.95f, 0.45f, 0.40f, 1.0f));
  ui.ProgressBar({hud_panel.x + 56.0f, hud_panel.y + 36.0f, 228.0f, 16.0f},
                 run.hero_hp / std::max(1.0f, run.hero_max_hp),
                 engine::renderer::draw2d::Color(0.84f, 0.24f, 0.24f, 1.0f));

  const auto* lc = registry_->TryGetComponent<LanternComponent>(room_.lantern);
  const std::string flame_tag = (lc != nullptr && lc->bright_mode) ? "OIL*" : "OIL ";
  ui.Label(flame_tag, {hud_panel.x + 12.0f, hud_panel.y + 13.0f}, assets.ui_font,
           engine::renderer::draw2d::Color(1.0f, 0.78f, 0.30f, 1.0f));
  ui.ProgressBar({hud_panel.x + 56.0f, hud_panel.y + 11.0f, 228.0f, 16.0f},
                 run.lantern_oil / 100.0f,
                 engine::renderer::draw2d::Color(0.95f, 0.62f, 0.16f, 1.0f));

  // Relic badge bar (top-center-left)
  if (run.relics != RelicBits::kNone) {
    std::string relic_str = "Relics:";
    if (run.relics & RelicBits::kSunstoneLens)
      relic_str += " [Sunstone]";
    if (run.relics & RelicBits::kMothWingCloak)
      relic_str += " [MothCloak]";
    if (run.relics & RelicBits::kBrimstoneWick)
      relic_str += " [Wick]";
    if (run.relics & RelicBits::kMirrorBuckler)
      relic_str += " [Buckler]";
    ui.Label(relic_str, {328.0f, h - 34.0f}, assets.ui_font,
             engine::renderer::draw2d::Color(1.0f, 0.88f, 0.45f, 1.0f));
  }

  // Boss HP bar
  if (room_.room_index == 3 && registry_->IsAlive(room_.warden)) {
    if (const auto* bhp = registry_->TryGetComponent<engine::ecs::HealthComponent>(room_.warden)) {
      const engine::ui::Rect boss_bar{(w - 420.0f) * 0.5f, h - 54.0f, 420.0f, 20.0f};
      ui.Label("THE HOLLOW WARDEN", {boss_bar.x + 122.0f, boss_bar.y + 24.0f}, assets.ui_font,
               engine::renderer::draw2d::Color(1.0f, 0.70f, 0.35f, 1.0f));
      ui.ProgressBar(boss_bar, bhp->hp / std::max(1.0f, bhp->max_hp),
                     engine::renderer::draw2d::Color(0.92f, 0.28f, 0.18f, 1.0f));
    }
  }

  // Tweened Room Title Banner
  if (banner_hold_timer_ > 0.0f) {
    const float slide = banner_tween_.GetValue();
    const float alpha = std::clamp(banner_hold_timer_ * 1.4f, 0.0f, 1.0f);
    const engine::ui::Rect banner{(w - 440.0f) * 0.5f, h - 135.0f * slide, 440.0f, 42.0f};
    ui.Panel(banner, engine::renderer::draw2d::Color(0.08f, 0.08f, 0.12f, 0.85f * alpha),
             engine::renderer::draw2d::Color(0.95f, 0.72f, 0.28f, alpha), 1.5f);
    ui.Label(room_.room_title, {banner.x + 65.0f, banner.y + 13.0f}, assets.ui_font,
             engine::renderer::draw2d::Color(1.0f, 0.88f, 0.56f, alpha));
  }

  ui.Label(
      "WASD Move | J Sword | K Sunbeam | L Orb | F Nova | Space Dash | Tab Flame | Q Block | ~ "
      "Console | F3 Stats",
      {14.0f, 14.0f}, assets.ui_font, engine::renderer::draw2d::Color(0.76f, 0.78f, 0.84f, 0.90f));

  ui.EndFrame();
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

  app_->Stats().Render(w, h, assets.ui_font);
  app_->Console().Render(w, h, assets.ui_font);
}

void DungeonScene::OnRender() {
  if (!registry_) {
    return;
  }

  const float w = app_->ViewportWidth();
  const float h = app_->ViewportHeight();

  auto* cam = registry_->TryGetComponent<engine::ecs::Camera2DComponent>(room_.camera);
  if (cam == nullptr) {
    return;
  }
  cam->viewport_width = w;
  cam->viewport_height = h;
  const engine::math::Matrix4 vp = engine::ecs::Camera2DSystem::GetViewProjection(*cam);
  const engine::ecs::CameraBounds2D bounds = engine::ecs::Camera2DSystem::GetVisibleBounds(*cam);

  // 1. Render off-screen lightmap BEFORE PostProcessor::BeginScene()
  engine::ecs::Lighting2DSystem::RenderLightmap(app_->Lights(), vp, *registry_);

  // 2. Render lit scene into PostProcessor FBO
  app_->PostFx().BeginScene();
  engine::renderer::hal::RenderCommand::SetClearColor(
      engine::renderer::draw2d::Color(0.04f, 0.04f, 0.07f, 1.0f));
  engine::renderer::hal::RenderCommand::Clear();

  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(vp);

  auto* tm = registry_->TryGetComponent<engine::ecs::TilemapComponent>(room_.tilemap_entity);
  if (tm != nullptr && tm->visible) {
    const bool had_canopy = tm->map.layers.size() > 2;
    const bool canopy_vis = had_canopy ? tm->map.layers[2].visible : false;
    if (had_canopy) {
      tm->map.layers[2].visible = false;
    }
    engine::ecs::TilemapSystem::Render(*registry_, bounds.min, bounds.max);
    if (had_canopy) {
      tm->map.layers[2].visible = canopy_vis;
    }
  }

  RenderEntitiesYSorted();

  if (tm != nullptr && tm->visible && tm->map.layers.size() > 2 && tm->map.layers[2].visible) {
    const bool vis0 = tm->map.layers[0].visible;
    const bool vis1 = tm->map.layers[1].visible;
    tm->map.layers[0].visible = false;
    tm->map.layers[1].visible = false;
    engine::ecs::TilemapSystem::Render(*registry_, bounds.min, bounds.max);
    tm->map.layers[0].visible = vis0;
    tm->map.layers[1].visible = vis1;
  }

  engine::ecs::ParticleSystem::Render(*registry_);
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

  // Optional collider overlay inside world space
  if (debug_draw_.IsEnabled()) {
    debug_draw_.DrawColliders(*registry_);
    debug_draw_.DrawTilemapColliders(*registry_);
    debug_draw_.Flush(vp);
  }

  // 3. Multiply lightmap onto world inside PostProcessor scene FBO
  app_->Lights().CompositeMultiply(w, h);

  // 4. Present Bloom / Vignette / ScreenFade to FBO 0
  app_->PostFx().EndSceneAndPresent(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h));

  // 5. Screen-space HUD & Overlays on FBO 0
  RenderHudAndOverlays(w, h);
}

}  // namespace emberkeep
