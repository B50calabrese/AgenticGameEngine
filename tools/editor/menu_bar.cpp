#include "menu_bar.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include <imgui.h>

namespace editor {

void DrawMainMenuBar(EditorState& state) {
  if (!ImGui::BeginMainMenuBar()) {
    return;
  }

  static char scene_path_buf[256] = "";
  if (scene_path_buf[0] == '\0') {
    const std::string def_scene =
        (std::filesystem::temp_directory_path() / "age_editor.scene").string();
    std::snprintf(scene_path_buf, sizeof(scene_path_buf), "%s", def_scene.c_str());
  }

  if (ImGui::BeginMenu("File")) {
    ImGui::InputText("Scene Path", scene_path_buf, sizeof(scene_path_buf));
    if (ImGui::MenuItem("New Scene")) {
      state.registry = engine::ecs::Registry();
      state.selected = engine::ecs::kNullEntity;
    }
    if (ImGui::MenuItem("Save Scene")) {
      engine::serialization::SceneSerializer::Save(scene_path_buf, state.registry);
    }
    if (ImGui::MenuItem("Load Scene")) {
      engine::serialization::SceneSerializer::Load(scene_path_buf, state.registry, &state.selected);
    }
    ImGui::EndMenu();
  }
  ImGui::Separator();

  if (ImGui::Button(state.is_playing ? "Stop" : "Play")) {
    if (!state.is_playing) {
      engine::serialization::SceneSerializer::Save(state.play_snapshot_path, state.registry);
      state.is_playing = true;
    } else {
      state.is_playing = false;
      engine::serialization::SceneSerializer::Load(state.play_snapshot_path, state.registry,
                                                   &state.selected);
      state.lua_vm.BindRegistry(&state.registry);
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Launch Runtime")) {
    const std::string play_scene =
        (std::filesystem::temp_directory_path() / "age_editor_play.scene").string();
    engine::serialization::SceneSerializer::Save(play_scene, state.registry);
    const std::string cmd = "./build/tools/age_runtime --scene \"" + play_scene + "\" &";
    const int rc = std::system(cmd.c_str());
    (void)rc;
  }
  ImGui::SameLine();
  if (ImGui::Button("Play Showcase Game")) {
    const int rc = std::system("./build/tools/age_runtime demos/games/showcase_game/project.age &");
    (void)rc;
  }

  ImGui::Text("  |  Zoom: %.2fx", state.cam_zoom);
  ImGui::Separator();
  ImGui::Checkbox("Grid", &state.show_grid);
  ImGui::Checkbox("Snap", &state.snap_to_grid);
  ImGui::SetNextItemWidth(60.0f);
  ImGui::DragFloat("##GridSize", &state.grid_size, 1.0f, 8.0f, 128.0f, "%.0fpx");
  ImGui::EndMainMenuBar();
}

}  // namespace editor
