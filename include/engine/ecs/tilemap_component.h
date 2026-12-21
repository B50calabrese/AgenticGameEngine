#ifndef ENGINE_ECS_TILEMAP_COMPONENT_H_
#define ENGINE_ECS_TILEMAP_COMPONENT_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"
#include "engine/math/vector2.h"
#include "engine/renderer/tilemap/tilemap.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::ecs {

/**
 * @brief ECS component attaching a renderer Tilemap to an entity's transform,
 * with optional automatic static BoxCollider2DComponent generation.
 */
struct TilemapComponent {
  engine::renderer::tilemap::Tilemap map;
  engine::math::Vector2 offset{0.0f, 0.0f};
  std::uint32_t collider_layer = 0x00000001u;
  std::uint32_t collider_mask = 0xFFFFFFFFu;
  std::vector<EntityId> baked_collider_entities;
  bool colliders_dirty = true;
  bool visible = true;
};

/**
 * @brief Registry-driven ECS system for rendering TilemapComponent entities and
 * synchronizing their greedy merged BoxCollider2DComponent entities.
 */
class TilemapSystem {
 public:
  /**
   * @brief Renders all visible TilemapComponent entities inside an active
   * PrimitiveRenderer batch using WorldTransform2DComponent (if present) or
   * Transform2DComponent plus `offset`.
   */
  static void Render(Registry& registry);

  /**
   * @brief Renders visible TilemapComponent entities culled to `[view_min, view_max]`.
   */
  static void Render(Registry& registry, const engine::math::Vector2& view_min,
                     const engine::math::Vector2& view_max);

  /**
   * @brief Destroys any previously baked collider entities for `tilemap_entity`
   * and spawns fresh static BoxCollider2DComponent entities from
   * BakeTilemapColliders().
   * @return Number of merged collider entities spawned.
   */
  static std::size_t SyncColliders(Registry& registry, EntityId tilemap_entity);

  /**
   * @brief Syncs colliders for every TilemapComponent entity marked `colliders_dirty`.
   * @return Total number of merged collider entities spawned.
   */
  static std::size_t SyncAllDirtyColliders(Registry& registry);

  /**
   * @brief Destroys all baked collider entities tracked by `tilemap_entity`.
   */
  static void ClearColliders(Registry& registry, EntityId tilemap_entity);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_TILEMAP_COMPONENT_H_
