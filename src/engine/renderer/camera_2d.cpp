#include "engine/renderer/camera_2d.h"

#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"

#include <algorithm>
#include <cmath>

namespace engine::renderer {

void Camera2DSystem::Update(engine::ecs::Registry& registry, float dt) {
  registry.GetView<Camera2DComponent>().Each([&](engine::ecs::EntityId, Camera2DComponent& cam) {
    cam.zoom = std::clamp(cam.zoom, 0.1f, 10.0f);

    // 1. Follow target outside deadzone with exponential damping
    if (cam.target != engine::ecs::kNullEntity && registry.IsAlive(cam.target)) {
      engine::math::Vector2 target_pos{0.0f, 0.0f};
      if (const auto* wt =
              registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(cam.target)) {
        target_pos = wt->position;
      } else if (const auto* tf =
                     registry.TryGetComponent<engine::ecs::Transform2DComponent>(cam.target)) {
        target_pos = tf->position;
      }

      engine::math::Vector2 desired = cam.position;
      const float dx = target_pos.x - cam.position.x;
      const float dy = target_pos.y - cam.position.y;
      if (std::fabs(dx) > cam.deadzone.x) {
        desired.x = target_pos.x - (dx > 0.0f ? cam.deadzone.x : -cam.deadzone.x);
      }
      if (std::fabs(dy) > cam.deadzone.y) {
        desired.y = target_pos.y - (dy > 0.0f ? cam.deadzone.y : -cam.deadzone.y);
      }

      if (cam.follow_smoothing <= 0.0f) {
        cam.position = desired;
      } else {
        const float alpha = 1.0f - std::exp(-cam.follow_smoothing * std::max(0.0f, dt));
        cam.position.x += (desired.x - cam.position.x) * alpha;
        cam.position.y += (desired.y - cam.position.y) * alpha;
      }
    }

    // 2. Clamp to world bounds (accounting for visible half-extents)
    if (cam.clamp_to_bounds) {
      const float half_w = (cam.viewport_width * 0.5f) / cam.zoom;
      const float half_h = (cam.viewport_height * 0.5f) / cam.zoom;
      const float min_x = cam.bounds_min.x + half_w;
      const float max_x = cam.bounds_max.x - half_w;
      const float min_y = cam.bounds_min.y + half_h;
      const float max_y = cam.bounds_max.y - half_h;

      if (min_x <= max_x) {
        cam.position.x = std::clamp(cam.position.x, min_x, max_x);
      } else {
        cam.position.x = (cam.bounds_min.x + cam.bounds_max.x) * 0.5f;
      }
      if (min_y <= max_y) {
        cam.position.y = std::clamp(cam.position.y, min_y, max_y);
      } else {
        cam.position.y = (cam.bounds_min.y + cam.bounds_max.y) * 0.5f;
      }
    }

    // 3. Trauma-based screen shake (quadratic intensity)
    if (cam.trauma > 0.0f) {
      cam.shake_time += dt;
      const float shake = cam.trauma * cam.trauma;
      cam.shake_offset.x = std::sin(cam.shake_time * 53.0f) * cam.max_shake_offset * shake;
      cam.shake_offset.y = std::cos(cam.shake_time * 67.0f) * cam.max_shake_offset * shake;
      cam.trauma = std::max(0.0f, cam.trauma - cam.trauma_decay * dt);
    } else {
      cam.shake_offset = {0.0f, 0.0f};
    }
  });
}

engine::math::Matrix4 Camera2DSystem::GetViewProjection(const Camera2DComponent& cam) {
  const float safe_zoom = std::max(0.1f, cam.zoom);
  const float half_w = (cam.viewport_width * 0.5f) / safe_zoom;
  const float half_h = (cam.viewport_height * 0.5f) / safe_zoom;
  const float cx = cam.position.x + cam.shake_offset.x;
  const float cy = cam.position.y + cam.shake_offset.y;
  return engine::math::Matrix4::Orthographic(cx - half_w, cx + half_w, cy - half_h, cy + half_h,
                                             -1.0f, 1.0f);
}

engine::math::Vector2 Camera2DSystem::ScreenToWorld(const Camera2DComponent& cam,
                                                    const engine::math::Vector2& screen_pos) {
  const float safe_zoom = std::max(0.1f, cam.zoom);
  const float cx = cam.position.x + cam.shake_offset.x;
  const float cy = cam.position.y + cam.shake_offset.y;
  return {cx + (screen_pos.x - cam.viewport_width * 0.5f) / safe_zoom,
          cy + (screen_pos.y - cam.viewport_height * 0.5f) / safe_zoom};
}

engine::math::Vector2 Camera2DSystem::WorldToScreen(const Camera2DComponent& cam,
                                                    const engine::math::Vector2& world_pos) {
  const float safe_zoom = std::max(0.1f, cam.zoom);
  const float cx = cam.position.x + cam.shake_offset.x;
  const float cy = cam.position.y + cam.shake_offset.y;
  return {(world_pos.x - cx) * safe_zoom + cam.viewport_width * 0.5f,
          (world_pos.y - cy) * safe_zoom + cam.viewport_height * 0.5f};
}

CameraBounds2D Camera2DSystem::GetVisibleBounds(const Camera2DComponent& cam) {
  const float safe_zoom = std::max(0.1f, cam.zoom);
  const float half_w = (cam.viewport_width * 0.5f) / safe_zoom;
  const float half_h = (cam.viewport_height * 0.5f) / safe_zoom;
  const float cx = cam.position.x + cam.shake_offset.x;
  const float cy = cam.position.y + cam.shake_offset.y;
  return {{cx - half_w, cy - half_h}, {cx + half_w, cy + half_h}};
}

}  // namespace engine::renderer
