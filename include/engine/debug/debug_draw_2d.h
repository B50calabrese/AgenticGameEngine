#ifndef ENGINE_DEBUG_DEBUG_DRAW_2D_H_
#define ENGINE_DEBUG_DEBUG_DRAW_2D_H_

#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/registry.h"
#include "engine/math/matrix4.h"
#include "engine/math/vector2.h"
#include "engine/physics/physics_2d.h"
#include "engine/renderer/draw2d/color.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::debug {

/**
 * @brief Lightweight, toggleable world-space 2D debug renderer built on
 * PrimitiveRenderer. Retains queued buffer capacity across frames to avoid
 * per-frame heap allocations.
 */
class DebugDraw2D {
 public:
  void SetEnabled(bool enabled) {
    enabled_ = enabled;
  }
  bool IsEnabled() const {
    return enabled_;
  }
  void Toggle() {
    enabled_ = !enabled_;
  }

  void DrawLine(const engine::math::Vector2& start, const engine::math::Vector2& end,
                const engine::renderer::draw2d::Color& color, float line_width = 1.0f);
  void DrawBox(float x, float y, float width, float height,
               const engine::renderer::draw2d::Color& color, float line_width = 1.0f);
  void DrawBox(const engine::math::Vector2& position, const engine::math::Vector2& size,
               const engine::renderer::draw2d::Color& color, float line_width = 1.0f);
  void DrawCircle(const engine::math::Vector2& center, float radius,
                  const engine::renderer::draw2d::Color& color, std::uint32_t segments = 24,
                  float line_width = 1.0f);
  void DrawRayHit(const engine::math::Vector2& origin, const engine::math::Vector2& direction,
                  float max_distance, const engine::physics::RaycastHit2D& hit);

  void DrawColliders(
      const engine::ecs::Registry& registry,
      const engine::renderer::draw2d::Color& solid_color = engine::renderer::draw2d::Color::Green(),
      const engine::renderer::draw2d::Color& trigger_color =
          engine::renderer::draw2d::Color::Yellow());
  void DrawTilemapColliders(
      const engine::ecs::Registry& registry,
      const engine::renderer::draw2d::Color& color = engine::renderer::draw2d::Color::Magenta());
  void DrawCameraBounds(const engine::ecs::Camera2DComponent& cam,
                        const engine::renderer::draw2d::Color& deadzone_color =
                            engine::renderer::draw2d::Color::Cyan(),
                        const engine::renderer::draw2d::Color& bounds_color =
                            engine::renderer::draw2d::Color::Orange());

  /**
   * @brief Opens a PrimitiveRenderer batch with `view_projection`, renders queued
   * commands, ends the batch, and clears commands (preserving vector capacity).
   */
  void Flush(const engine::math::Matrix4& view_projection);

  /**
   * @brief Renders queued commands inside an already-active PrimitiveRenderer
   * batch and clears commands (preserving vector capacity).
   */
  void FlushInActiveBatch();

  void Clear() {
    commands_.clear();
  }
  std::size_t GetQueuedCommandCount() const {
    return commands_.size();
  }

 private:
  enum class CommandType {
    kLine = 0,
    kBox,
    kCircle,
  };

  struct Command {
    CommandType type = CommandType::kLine;
    engine::math::Vector2 a{0.0f, 0.0f};
    engine::math::Vector2 b{0.0f, 0.0f};
    float radius = 0.0f;
    std::uint32_t segments = 24;
    float line_width = 1.0f;
    engine::renderer::draw2d::Color color = engine::renderer::draw2d::Color::White();
  };

  bool enabled_ = true;
  std::vector<Command> commands_;
};

}  // namespace engine::debug

#endif  // ENGINE_DEBUG_DEBUG_DRAW_2D_H_
