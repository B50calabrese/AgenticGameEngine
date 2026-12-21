#ifndef ENGINE_ECS_SPRITE_COMPONENT_H_
#define ENGINE_ECS_SPRITE_COMPONENT_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/sprite_animation.h"

#include <memory>
#include <string>
#include <unordered_map>

namespace engine::ecs {

struct SpriteComponent {
  engine::math::Vector2 size{32.0f, 32.0f};
  engine::renderer::draw2d::Color color = engine::renderer::draw2d::Color::White();
  std::shared_ptr<engine::renderer::hal::Texture2D> texture = nullptr;
  engine::renderer::sprites::SpriteAnimation animation;
  std::unordered_map<std::string, engine::renderer::sprites::SpriteAnimation> clips;
  std::string current_clip = "idle";
  bool flip_x = false;
  bool flip_y = false;
  engine::math::Vector2 pivot{0.5f, 0.5f};
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_SPRITE_COMPONENT_H_
