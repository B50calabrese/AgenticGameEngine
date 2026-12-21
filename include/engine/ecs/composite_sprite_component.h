#ifndef ENGINE_ECS_COMPOSITE_SPRITE_COMPONENT_H_
#define ENGINE_ECS_COMPOSITE_SPRITE_COMPONENT_H_

#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/renderer/sprites/composite_sprite.h"
#include "engine/renderer/sprites/composite_sprite_renderer.h"

#include <algorithm>
#include <vector>

namespace engine::ecs {

/**
 * @brief Optional ECS wrapper storing a standalone CompositeSprite on an entity.
 */
struct CompositeSpriteComponent {
  engine::renderer::sprites::CompositeSprite sprite;
  float scale = 1.0f;
  float depth_offset = 0.0f;
  bool visible = true;
};

/**
 * @brief Thin ECS adapter forwarding Registry views to the standalone composite sprite API.
 */
class CompositeSpriteSystem {
 public:
  static void Update(Registry& registry, const engine::renderer::sprites::RigRegistry& rigs,
                     float dt) {
    registry.GetView<CompositeSpriteComponent>().Each(
        [&](EntityId, CompositeSpriteComponent& comp) {
          engine::renderer::sprites::AdvanceCompositeAnimation(&comp.sprite, rigs, dt);
        });
  }

  static void BuildDrawList(Registry& registry, const engine::renderer::sprites::RigRegistry& rigs,
                            const engine::renderer::sprites::VisualCatalog& catalog,
                            std::vector<engine::renderer::sprites::CompositeQuad>* out_quads) {
    if (out_quads == nullptr) {
      return;
    }
    const std::size_t start_idx = out_quads->size();
    registry.GetView<Transform2DComponent, CompositeSpriteComponent>().Each(
        [&](EntityId eid, const Transform2DComponent& tf, const CompositeSpriteComponent& comp) {
          if (!comp.visible) {
            return;
          }
          engine::math::Vector2 world_pos = tf.position;
          if (const auto* world_tf = registry.TryGetComponent<WorldTransform2DComponent>(eid)) {
            world_pos = world_tf->position;
          }
          const float world_depth = -world_pos.y + comp.depth_offset;
          engine::renderer::sprites::BuildCompositeDrawList(comp.sprite, rigs, catalog, world_pos,
                                                            world_depth, comp.scale, out_quads);
        });

    if (out_quads->size() - start_idx > 1) {
      std::stable_sort(out_quads->begin() + static_cast<std::ptrdiff_t>(start_idx),
                       out_quads->end(),
                       [](const engine::renderer::sprites::CompositeQuad& a,
                          const engine::renderer::sprites::CompositeQuad& b) {
                         return a.sort_key < b.sort_key;
                       });
    }
  }
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_COMPOSITE_SPRITE_COMPONENT_H_
