#ifndef ENGINE_ECS_GAMEPLAY_COMPONENTS_H_
#define ENGINE_ECS_GAMEPLAY_COMPONENTS_H_

#include <cstdint>
#include <string>

namespace engine::ecs {

struct TagComponent {
  std::string tag;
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

struct HealthComponent {
  float hp = 100.0f;
  float max_hp = 100.0f;
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_GAMEPLAY_COMPONENTS_H_
