#ifndef TOOLS_EDITOR_EDITOR_STATE_H_
#define TOOLS_EDITOR_EDITOR_STATE_H_

#include "engine/engine.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace editor {

struct EditorState {
  engine::ecs::Registry registry;
  engine::ecs::EntityId selected = engine::ecs::kNullEntity;
  float cam_x = -480.0f;
  float cam_y = -270.0f;
  float cam_zoom = 1.0f;
  float grid_size = 32.0f;
  bool show_grid = true;
  bool snap_to_grid = true;
  bool is_playing = false;
  bool is_dragging_entity = false;
  std::shared_ptr<engine::renderer::Framebuffer> scene_fbo;
  std::shared_ptr<engine::renderer::Framebuffer> game_fbo;
  engine::math::Vector2 scene_viewport_size{960.0f, 540.0f};
  engine::math::Vector2 game_viewport_size{960.0f, 540.0f};
  bool scene_viewport_hovered = false;
  bool scene_viewport_focused = false;
  std::filesystem::path asset_root;
  std::filesystem::path asset_current_dir;
  std::string play_snapshot_path;
  engine::scripting::LuaState lua_vm;
  std::vector<std::string> console_logs;
};

}  // namespace editor

#endif  // TOOLS_EDITOR_EDITOR_STATE_H_
