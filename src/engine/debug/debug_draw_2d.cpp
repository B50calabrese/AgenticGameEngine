#include "engine/debug/debug_draw_2d.h"

#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/tilemap/tilemap.h"

#include <algorithm>
#include <cmath>

namespace engine::debug {

namespace {

constexpr float kTwoPi = 6.28318530718f;

void EmitCircleLines(const engine::math::Vector2& center, float radius, std::uint32_t segments,
                     const engine::renderer::draw2d::Color& color, float line_width) {
  if (radius <= 0.0f) {
    return;
  }
  const std::uint32_t segs = std::max<std::uint32_t>(3u, segments);
  const float step = kTwoPi / static_cast<float>(segs);
  engine::math::Vector2 prev{center.x + radius, center.y};
  for (std::uint32_t i = 1; i <= segs; ++i) {
    const float angle = step * static_cast<float>(i);
    const engine::math::Vector2 next{center.x + std::cos(angle) * radius,
                                     center.y + std::sin(angle) * radius};
    engine::renderer::draw2d::PrimitiveRenderer::DrawLine(prev, next, color, line_width);
    prev = next;
  }
}

}  // namespace

void DebugDraw2D::DrawLine(const engine::math::Vector2& start, const engine::math::Vector2& end,
                           const engine::renderer::draw2d::Color& color, float line_width) {
  if (!enabled_) {
    return;
  }
  commands_.push_back({CommandType::kLine, start, end, 0.0f, 0u, line_width, color});
}

void DebugDraw2D::DrawBox(float x, float y, float width, float height,
                          const engine::renderer::draw2d::Color& color, float line_width) {
  if (!enabled_) {
    return;
  }
  commands_.push_back({CommandType::kBox, {x, y}, {width, height}, 0.0f, 0u, line_width, color});
}

void DebugDraw2D::DrawBox(const engine::math::Vector2& position, const engine::math::Vector2& size,
                          const engine::renderer::draw2d::Color& color, float line_width) {
  DrawBox(position.x, position.y, size.x, size.y, color, line_width);
}

void DebugDraw2D::DrawCircle(const engine::math::Vector2& center, float radius,
                             const engine::renderer::draw2d::Color& color, std::uint32_t segments,
                             float line_width) {
  if (!enabled_ || radius <= 0.0f) {
    return;
  }
  commands_.push_back(
      {CommandType::kCircle, center, {0.0f, 0.0f}, radius, segments, line_width, color});
}

void DebugDraw2D::DrawRayHit(const engine::math::Vector2& origin,
                             const engine::math::Vector2& direction, float max_distance,
                             const engine::physics::RaycastHit2D& hit) {
  if (!enabled_) {
    return;
  }
  const float len_sq = direction.x * direction.x + direction.y * direction.y;
  engine::math::Vector2 dir{1.0f, 0.0f};
  if (len_sq > 1e-8f) {
    const float inv_len = 1.0f / std::sqrt(len_sq);
    dir = {direction.x * inv_len, direction.y * inv_len};
  }

  const engine::math::Vector2 end_pt =
      hit.hit
          ? hit.point
          : engine::math::Vector2{origin.x + dir.x * max_distance, origin.y + dir.y * max_distance};
  DrawLine(
      origin, end_pt,
      hit.hit ? engine::renderer::draw2d::Color::Red() : engine::renderer::draw2d::Color::Green(),
      1.5f);
  if (hit.hit) {
    DrawCircle(hit.point, 4.0f, engine::renderer::draw2d::Color::Yellow(), 12, 1.5f);
    DrawLine(hit.point, {hit.point.x + hit.normal.x * 16.0f, hit.point.y + hit.normal.y * 16.0f},
             engine::renderer::draw2d::Color::Cyan(), 1.5f);
  }
}

void DebugDraw2D::DrawColliders(const engine::ecs::Registry& registry,
                                const engine::renderer::draw2d::Color& solid_color,
                                const engine::renderer::draw2d::Color& trigger_color) {
  if (!enabled_) {
    return;
  }
  registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          const engine::ecs::BoxCollider2DComponent& bc) {
        engine::math::Vector2 base_pos = tf.position;
        if (const auto* wt =
                registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(eid)) {
          base_pos = wt->position;
        }
        DrawBox(base_pos.x + bc.offset.x, base_pos.y + bc.offset.y, bc.size.x, bc.size.y,
                bc.is_trigger ? trigger_color : solid_color, 1.0f);
      });
}

void DebugDraw2D::DrawTilemapColliders(const engine::ecs::Registry& registry,
                                       const engine::renderer::draw2d::Color& color) {
  if (!enabled_) {
    return;
  }
  registry.GetView<engine::ecs::TilemapComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TilemapComponent& tm) {
        engine::math::Vector2 origin = tm.offset;
        if (const auto* wt =
                registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(eid)) {
          origin = wt->position + tm.offset;
        } else if (const auto* tf =
                       registry.TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
          origin = tf->position + tm.offset;
        }
        const auto rects = engine::renderer::tilemap::BakeTilemapColliders(tm.map, origin);
        for (const auto& rect : rects) {
          DrawBox(rect.x, rect.y, rect.width, rect.height, color, 1.5f);
        }
      });
}

void DebugDraw2D::DrawCameraBounds(const engine::ecs::Camera2DComponent& cam,
                                   const engine::renderer::draw2d::Color& deadzone_color,
                                   const engine::renderer::draw2d::Color& bounds_color) {
  if (!enabled_) {
    return;
  }
  if (cam.deadzone.x > 0.0f && cam.deadzone.y > 0.0f) {
    DrawBox(cam.position.x - cam.deadzone.x, cam.position.y - cam.deadzone.y, cam.deadzone.x * 2.0f,
            cam.deadzone.y * 2.0f, deadzone_color, 1.5f);
  }
  DrawLine({cam.position.x - 6.0f, cam.position.y}, {cam.position.x + 6.0f, cam.position.y},
           deadzone_color, 1.0f);
  DrawLine({cam.position.x, cam.position.y - 6.0f}, {cam.position.x, cam.position.y + 6.0f},
           deadzone_color, 1.0f);

  if (cam.clamp_to_bounds) {
    DrawBox(cam.bounds_min.x, cam.bounds_min.y, cam.bounds_max.x - cam.bounds_min.x,
            cam.bounds_max.y - cam.bounds_min.y, bounds_color, 2.0f);
  }
}

void DebugDraw2D::FlushInActiveBatch() {
  if (!enabled_ || commands_.empty()) {
    commands_.clear();
    return;
  }
  for (const auto& cmd : commands_) {
    switch (cmd.type) {
      case CommandType::kLine:
        engine::renderer::draw2d::PrimitiveRenderer::DrawLine(cmd.a, cmd.b, cmd.color,
                                                              cmd.line_width);
        break;
      case CommandType::kBox:
        engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
            cmd.a.x, cmd.a.y, cmd.b.x, cmd.b.y, cmd.color, cmd.line_width);
        break;
      case CommandType::kCircle:
        EmitCircleLines(cmd.a, cmd.radius, cmd.segments, cmd.color, cmd.line_width);
        break;
    }
  }
  commands_.clear();
}

void DebugDraw2D::Flush(const engine::math::Matrix4& view_projection) {
  if (!enabled_ || commands_.empty()) {
    commands_.clear();
    return;
  }
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_projection);
  FlushInActiveBatch();
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}

}  // namespace engine::debug
