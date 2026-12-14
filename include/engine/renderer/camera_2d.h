#ifndef ENGINE_RENDERER_CAMERA_2D_H_
#define ENGINE_RENDERER_CAMERA_2D_H_

#include "engine/ecs/entity.h"
#include "engine/ecs/registry.h"
#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"

#include <algorithm>
#include <cstdint>

namespace engine::renderer {

/**
 * @brief First-class 2D camera ECS component supporting smooth target follow,
 * deadzone, world bounds clamping, zoom, and trauma-based screen shake.
 */
struct Camera2DComponent {
  engine::math::Vector2 position{0.0f, 0.0f};
  float zoom = 1.0f;
  float viewport_width = 960.0f;
  float viewport_height = 540.0f;

  // Target follow & deadzone
  engine::ecs::EntityId target = engine::ecs::kNullEntity;
  float follow_smoothing = 8.0f;
  engine::math::Vector2 deadzone{40.0f, 30.0f};

  // World bounds clamping
  bool clamp_to_bounds = false;
  engine::math::Vector2 bounds_min{0.0f, 0.0f};
  engine::math::Vector2 bounds_max{2000.0f, 2000.0f};

  // Trauma screen shake
  float trauma = 0.0f;
  float trauma_decay = 1.8f;
  float max_shake_offset = 14.0f;
  engine::math::Vector2 shake_offset{0.0f, 0.0f};
  float shake_time = 0.0f;

  void AddTrauma(float amount) {
    trauma = std::clamp(trauma + amount, 0.0f, 1.0f);
  }
};

struct CameraBounds2D {
  engine::math::Vector2 min{0.0f, 0.0f};
  engine::math::Vector2 max{0.0f, 0.0f};
};

/**
 * @brief Updates Camera2DComponent entities and computes view-projection
 * matrices and screen/world coordinate conversions.
 */
class Camera2DSystem {
 public:
  static void Update(engine::ecs::Registry& registry, float dt);

  /**
   * @brief Builds the orthographic view-projection matrix for `PrimitiveRenderer::BeginBatch`.
   */
  static engine::math::Matrix4 GetViewProjection(const Camera2DComponent& cam);

  /**
   * @brief Converts bottom-left screen coordinates [0..W, 0..H] to world space.
   */
  static engine::math::Vector2 ScreenToWorld(const Camera2DComponent& cam,
                                             const engine::math::Vector2& screen_pos);

  /**
   * @brief Converts world-space coordinates to bottom-left screen coordinates.
   */
  static engine::math::Vector2 WorldToScreen(const Camera2DComponent& cam,
                                             const engine::math::Vector2& world_pos);

  /**
   * @brief Computes the visible world-space AABB `[min, max]` accounting for zoom and shake.
   */
  static CameraBounds2D GetVisibleBounds(const Camera2DComponent& cam);
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_CAMERA_2D_H_
