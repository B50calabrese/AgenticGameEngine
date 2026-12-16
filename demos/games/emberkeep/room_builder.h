#ifndef DEMOS_GAMES_EMBERKEEP_ROOM_BUILDER_H_
#define DEMOS_GAMES_EMBERKEEP_ROOM_BUILDER_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"

#include <string>
#include <vector>

#include "emberkeep_assets.h"
#include "emberkeep_components.h"

namespace emberkeep {

struct RoomHandles {
  int room_index = 0;
  std::string room_title = "Chamber I - Threshold";
  engine::ecs::EntityId tilemap_entity = engine::ecs::kNullEntity;
  engine::ecs::EntityId hero = engine::ecs::kNullEntity;
  engine::ecs::EntityId lantern = engine::ecs::kNullEntity;
  engine::ecs::EntityId weapon = engine::ecs::kNullEntity;
  engine::ecs::EntityId shield = engine::ecs::kNullEntity;
  engine::ecs::EntityId camera = engine::ecs::kNullEntity;
  engine::ecs::EntityId brazier_group = engine::ecs::kNullEntity;
  engine::ecs::EntityId warden = engine::ecs::kNullEntity;
  std::vector<GateLink> gate_tiles;
};

/**
 * @brief Ensures project.age and all 4 room_*.scene files exist on disk using
 * SceneSerializer + ProjectManifest.
 */
void EnsureSerializedRoomsExist(const EmberkeepAssets& assets);

/**
 * @brief Loads `room_index` (0..3) into a fresh Registry via SceneSerializer
 * (with procedural fallback), syncs greedy tilemap colliders, resets physics
 * contacts, and hydrates Emberkeep gameplay components.
 */
RoomHandles LoadEmberkeepRoom(int room_index, const EmberkeepAssets& assets,
                              const RunState& run_state, engine::ecs::Registry* registry);

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_ROOM_BUILDER_H_
