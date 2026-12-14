#ifndef ENGINE_ECS_COMPONENTS_H_
#define ENGINE_ECS_COMPONENTS_H_

#include "engine/math/vector2.h"
#include "engine/renderer/color.h"
#include "engine/renderer/sprite_animation.h"
#include "engine/renderer/texture.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace engine::ecs {

struct TagComponent {
  std::string tag;
};

struct Transform2DComponent {
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 scale{1.0f, 1.0f};
  float rotation_radians = 0.0f;
};

struct SpriteComponent {
  engine::math::Vector2 size{32.0f, 32.0f};
  engine::renderer::Color color = engine::renderer::Color::White();
  std::shared_ptr<engine::renderer::Texture2D> texture = nullptr;
  engine::renderer::SpriteAnimation animation;
  std::unordered_map<std::string, engine::renderer::SpriteAnimation> clips;
  std::string current_clip = "idle";
  bool flip_x = false;
  bool flip_y = false;
  engine::math::Vector2 pivot{0.5f, 0.5f};
};

struct ScriptComponent {
  std::string script_path;
  bool initialized = false;
  std::int64_t last_write_time = 0;
};

struct AudioSourceComponent {
  std::string sound_path = "sfx/click.wav";
  float volume = 1.0f;
  bool loop = false;
  bool play_on_start = false;
};

struct RigidBody2DComponent {
  engine::math::Vector2 velocity{0.0f, 0.0f};
  float gravity_scale = 0.0f;
  float drag = 0.0f;
  bool is_kinematic = false;
};

struct BoxCollider2DComponent {
  engine::math::Vector2 size{32.0f, 32.0f};
  engine::math::Vector2 offset{0.0f, 0.0f};
  bool is_trigger = false;
  std::uint32_t layer = 0x00000001u;
  std::uint32_t mask = 0xFFFFFFFFu;
  bool is_one_way = false;
};

struct CircleCollider2DComponent {
  float radius = 16.0f;
  engine::math::Vector2 offset{0.0f, 0.0f};
  bool is_trigger = false;
  std::uint32_t layer = 0x00000001u;
  std::uint32_t mask = 0xFFFFFFFFu;
};

struct HealthComponent {
  float hp = 100.0f;
  float max_hp = 100.0f;
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_COMPONENTS_H_
