#ifndef DEMOS_GAMES_EMBERKEEP_SCENES_DUNGEON_SCENE_H_
#define DEMOS_GAMES_EMBERKEEP_SCENES_DUNGEON_SCENE_H_

#include "engine/core/easing.h"
#include "engine/core/scene.h"
#include "engine/debug/debug_draw_2d.h"
#include "engine/ecs/registry.h"
#include "engine/math/astar_2d.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/texture.h"
#include "engine/scripting/lua_state.h"

#include <memory>
#include <string>
#include <vector>

#include "emberkeep_components.h"
#include "room_builder.h"

namespace emberkeep {

class EmberkeepApp;

class DungeonScene : public engine::core::Scene {
 public:
  explicit DungeonScene(EmberkeepApp* app);
  ~DungeonScene() override;

  void OnEnter() override;
  void OnExit() override;
  void OnFixedUpdate(engine::core::Timestep fixed_dt) override;
  void OnUpdate(engine::core::Timestep dt) override;
  void OnRender() override;

 private:
  void LoadRoom(int room_index);
  void CleanupLuaAndRegistry();
  void WireHierarchyAndRoomEvents();
  void RegisterDevConsoleCommands();
  void RebuildNavGrid();
  void UpdateEnemyNavigation();
  void UpdateEnemyFacing();

  void UpdateHeroControls(float dt);
  void PerformMeleeCleave();
  void FireSunbeam();
  void FireCinderOrb();
  void TriggerNovaFlare();
  void DetonateBarrel(engine::ecs::EntityId barrel);
  void IgniteBrazier(engine::ecs::EntityId brazier);
  void ExtinguishBrazier(engine::ecs::EntityId brazier);
  void UpdateProjectilesAndBeams(float dt);
  void UpdateHazardsAndRoomClear(float dt);
  void RenderEntitiesYSorted();
  void RenderHudAndOverlays(float w, float h);

  struct DrawEntry {
    engine::math::Vector2 pos;
    engine::math::Vector2 size;
    std::shared_ptr<engine::renderer::hal::Texture2D> tex;
    engine::renderer::draw2d::SpriteDrawParams params;
    float y_sort = 0.0f;
    std::shared_ptr<engine::renderer::draw2d::Material2D> mat;
  };

  EmberkeepApp* app_ = nullptr;
  std::unique_ptr<engine::ecs::Registry> registry_;
  std::unique_ptr<engine::scripting::LuaState> lua_;
  RoomHandles room_{};
  engine::debug::DebugDraw2D debug_draw_;
  engine::math::AStarGrid2D nav_grid_;
  bool nav_grid_dirty_ = true;
  engine::core::Tween<float> banner_tween_{0.0f, 1.0f, 0.75f, engine::core::easing::EaseOutCubic};
  std::vector<DrawEntry> draw_scratch_;

  float banner_hold_timer_ = 0.0f;
  float fade_timer_ = 0.0f;
  bool fading_to_next_room_ = false;
  int pending_next_room_ = -1;
  float hazard_tick_timer_ = 0.0f;
  bool console_commands_registered_ = false;
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_SCENES_DUNGEON_SCENE_H_
