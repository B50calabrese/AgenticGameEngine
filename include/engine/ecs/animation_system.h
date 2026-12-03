#ifndef ENGINE_ECS_ANIMATION_SYSTEM_H_
#define ENGINE_ECS_ANIMATION_SYSTEM_H_

#include <string>

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"

namespace engine::ecs {

/**
 * @brief Drives multi-clip SpriteComponent animations, automatic clip
 * transitions (`next_clip`), and entity-scoped `"anim_finished"` events.
 */
class AnimationSystem {
 public:
  /**
   * @brief Switches `entity` to the named clip inside `SpriteComponent::clips`.
   * @param force_restart If true, restarts the clip from frame 0 even if it is
   * already playing.
   * @return True if the clip exists on `entity` and was activated.
   */
  static bool PlayClip(Registry& registry, EntityId entity,
                       const std::string& clip_name,
                       bool force_restart = false);

  /**
   * @brief Returns the active clip name of `entity` (or empty string if none).
   */
  static std::string GetCurrentClip(const Registry& registry, EntityId entity);

  /**
   * @brief Advances all SpriteComponent animations by `dt`, emitting
   * `"anim_finished"` on `registry.Events()` and executing `next_clip`
   * transitions whenever a non-looping clip completes.
   */
  static void Update(Registry& registry, float dt);
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_ANIMATION_SYSTEM_H_
