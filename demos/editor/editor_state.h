#ifndef DEMOS_EDITOR_EDITOR_STATE_H_
#define DEMOS_EDITOR_EDITOR_STATE_H_

#include "engine/engine.h"

#include <string>
#include <vector>

namespace editor {

struct EditorState {
  engine::ecs::Registry registry;
  engine::ecs::EntityId selected = engine::ecs::kNullEntity;
  float cam_x = 0.0f;
  float cam_y = 0.0f;
  float cam_zoom = 1.0f;
  float grid_size = 32.0f;
  bool show_grid = true;
  bool snap_to_grid = false;
  bool is_playing = false;
  engine::scripting::LuaState lua_vm;
  std::vector<std::string> console_logs;
};

}  // namespace editor

#endif  // DEMOS_EDITOR_EDITOR_STATE_H_
