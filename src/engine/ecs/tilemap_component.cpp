#include "engine/ecs/tilemap_component.h"

#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"

namespace engine::ecs {

namespace {

engine::math::Vector2 ResolveTilemapOrigin(Registry& registry, EntityId entity,
                                           const TilemapComponent& comp) {
  if (const auto* world_tf = registry.TryGetComponent<WorldTransform2DComponent>(entity)) {
    return world_tf->position + comp.offset;
  }
  if (const auto* tf = registry.TryGetComponent<Transform2DComponent>(entity)) {
    return tf->position + comp.offset;
  }
  return comp.offset;
}

}  // namespace

void TilemapSystem::Render(Registry& registry) {
  registry.GetView<Transform2DComponent, TilemapComponent>().Each(
      [&](EntityId eid, const Transform2DComponent& tf, const TilemapComponent& comp) {
        if (!comp.visible) {
          return;
        }
        engine::math::Vector2 origin = tf.position + comp.offset;
        if (const auto* world_tf = registry.TryGetComponent<WorldTransform2DComponent>(eid)) {
          origin = world_tf->position + comp.offset;
        }
        engine::renderer::tilemap::RenderTilemap(comp.map, origin);
      });
}

void TilemapSystem::Render(Registry& registry, const engine::math::Vector2& view_min,
                           const engine::math::Vector2& view_max) {
  registry.GetView<Transform2DComponent, TilemapComponent>().Each(
      [&](EntityId eid, const Transform2DComponent& tf, const TilemapComponent& comp) {
        if (!comp.visible) {
          return;
        }
        engine::math::Vector2 origin = tf.position + comp.offset;
        if (const auto* world_tf = registry.TryGetComponent<WorldTransform2DComponent>(eid)) {
          origin = world_tf->position + comp.offset;
        }
        engine::renderer::tilemap::RenderTilemap(comp.map, origin, view_min, view_max);
      });
}

void TilemapSystem::ClearColliders(Registry& registry, EntityId tilemap_entity) {
  auto* comp = registry.TryGetComponent<TilemapComponent>(tilemap_entity);
  if (!comp || comp->baked_collider_entities.empty()) {
    return;
  }

  bool any_destroyed = false;
  for (const EntityId id : comp->baked_collider_entities) {
    if (registry.IsAlive(id)) {
      registry.QueueDestroy(id);
      any_destroyed = true;
    }
  }
  comp->baked_collider_entities.clear();
  if (any_destroyed) {
    registry.FlushDestroyed();
  }
}

std::size_t TilemapSystem::SyncColliders(Registry& registry, EntityId tilemap_entity) {
  if (!registry.IsAlive(tilemap_entity) ||
      !registry.HasComponent<TilemapComponent>(tilemap_entity)) {
    return 0;
  }

  ClearColliders(registry, tilemap_entity);

  auto* comp = registry.TryGetComponent<TilemapComponent>(tilemap_entity);
  if (!comp) {
    return 0;
  }

  const engine::math::Vector2 origin = ResolveTilemapOrigin(registry, tilemap_entity, *comp);
  const auto boxes = engine::renderer::tilemap::BakeTilemapColliders(comp->map, origin);
  const std::uint32_t default_layer = comp->collider_layer;
  const std::uint32_t default_mask = comp->collider_mask;

  comp->baked_collider_entities.reserve(boxes.size());
  for (const auto& box : boxes) {
    const EntityId col_ent = registry.CreateEntity();
    registry.AddComponent<Transform2DComponent>(col_ent, engine::math::Vector2(box.x, box.y));
    auto& bc = registry.AddComponent<BoxCollider2DComponent>(col_ent);
    bc.size = {box.width, box.height};
    bc.is_trigger = box.is_trigger;
    bc.is_one_way =
        ((box.flags & engine::renderer::tilemap::TileFlagBits::kOneWay) != 0u ||
         box.collision_shape == engine::renderer::tilemap::TileCollisionShape::kOneWayTop) &&
        (box.flags & engine::renderer::tilemap::TileFlagBits::kSolid) == 0u;
    bc.layer = (box.collision_layer != 0x00000001u) ? box.collision_layer : default_layer;
    bc.mask = (box.collision_mask != 0xFFFFFFFFu) ? box.collision_mask : default_mask;
    comp->baked_collider_entities.push_back(col_ent);
  }

  comp->colliders_dirty = false;
  return boxes.size();
}

std::size_t TilemapSystem::SyncAllDirtyColliders(Registry& registry) {
  std::vector<EntityId> dirty_entities;
  registry.GetView<TilemapComponent>().Each([&](EntityId eid, const TilemapComponent& comp) {
    if (comp.colliders_dirty) {
      dirty_entities.push_back(eid);
    }
  });

  std::size_t total_spawned = 0;
  for (const EntityId eid : dirty_entities) {
    total_spawned += SyncColliders(registry, eid);
  }
  return total_spawned;
}

}  // namespace engine::ecs
