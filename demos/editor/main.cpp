#include "engine/engine.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#include "editor_state.h"
#include "hierarchy_panel.h"
#include "inspector_panel.h"
#include "sprite_editor_panel.h"

namespace {}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - 2D Editor";
  props.width = 1280;
  props.height = 720;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    return 1;
  }

  engine::audio::AudioEngine::Initialize();
  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());

  // Initialize Dear ImGui (docking)
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 4.0f;
  style.FrameRounding = 3.0f;
  style.FramePadding = ImVec2(6.0f, 4.0f);
  style.Colors[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.12f, 0.15f, 1.0f);
  style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.18f, 0.23f, 1.0f);
  style.Colors[ImGuiCol_Header] = ImVec4(0.22f, 0.35f, 0.55f, 0.7f);
  bool layout_initialized = false;

  GLFWwindow* native_win = static_cast<GLFWwindow*>(window->GetNativeWindow());
  ImGui_ImplGlfw_InitForOpenGL(native_win, true);
  ImGui_ImplOpenGL3_Init("#version 330");

  editor::EditorState state;
  auto& registry = state.registry;
  auto hero = registry.CreateEntity();
  registry.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
  registry.AddComponent<engine::ecs::Transform2DComponent>(hero, engine::math::Vector2(0.0f, 0.0f));
  registry.AddComponent<engine::ecs::SpriteComponent>(hero, engine::math::Vector2(48.0f, 48.0f),
                                                      engine::renderer::Color::Green());

  auto& selected = state.selected;
  selected = hero;
  bool is_playing = false;
  bool is_dragging_entity = false;
  bool show_grid = true;
  bool snap_to_grid = true;
  float grid_size = 32.0f;
  float cam_x = -640.0f;
  float cam_y = -360.0f;
  float cam_zoom = 1.0f;
  auto& lua_vm = state.lua_vm;
  lua_vm.RegisterEngineBindings();
  lua_vm.BindRegistry(&registry);
  std::unordered_map<engine::ecs::EntityId, engine::ecs::Transform2DComponent> play_snapshot;
  engine::core::Clock clock;
  auto& console_logs = state.console_logs;
  engine::core::Log::SetSink([&](engine::core::LogLevel lvl, std::string_view msg) {
    const char* prefix = "[INFO] ";
    if (lvl == engine::core::LogLevel::kWarn)
      prefix = "[WARN] ";
    else if (lvl == engine::core::LogLevel::kError)
      prefix = "[ERROR] ";
    console_logs.push_back(std::string(prefix) + std::string(msg));
    if (console_logs.size() > 200) {
      console_logs.erase(console_logs.begin());
    }
  });

  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    const float win_w = static_cast<float>(window->GetWidth());
    const float win_h = static_cast<float>(window->GetHeight());

    // ImGui Frame
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // 2D Viewport mouse interaction (when not hovering ImGui windows)
    if (!io.WantCaptureMouse) {
      if (io.MouseWheel != 0.0f) {
        cam_zoom = std::clamp(cam_zoom + io.MouseWheel * 0.1f, 0.25f, 4.0f);
      }
      if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ||
          ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        cam_x -= io.MouseDelta.x / cam_zoom;
        cam_y += io.MouseDelta.y / cam_zoom;
      }

      const float world_mx = cam_x + io.MousePos.x / cam_zoom;
      const float world_my = cam_y + (win_h - io.MousePos.y) / cam_zoom;

      if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        selected = engine::ecs::kNullEntity;
        is_dragging_entity = false;
        registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
            [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::SpriteComponent& sp) {
              const float w = sp.size.x * tf.scale.x;
              const float h = sp.size.y * tf.scale.y;
              if (world_mx >= tf.position.x && world_mx <= tf.position.x + w &&
                  world_my >= tf.position.y && world_my <= tf.position.y + h) {
                selected = eid;
                is_dragging_entity = true;
              }
            });
      }
      if (is_dragging_entity && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
          registry.IsAlive(selected)) {
        if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(selected)) {
          if (snap_to_grid && grid_size > 0.0f) {
            tf->position.x = std::round((world_mx - 20.0f) / grid_size) * grid_size;
            tf->position.y = std::round((world_my - 20.0f) / grid_size) * grid_size;
          } else {
            tf->position.x += io.MouseDelta.x / cam_zoom;
            tf->position.y -= io.MouseDelta.y / cam_zoom;
          }
        }
      } else {
        is_dragging_entity = false;
      }
    }

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.09f, 0.12f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    // Render 2D world entities with pan/zoom camera
    const auto view_proj = engine::math::Matrix4::Orthographic(
        cam_x, cam_x + win_w / cam_zoom, cam_y, cam_y + win_h / cam_zoom, -1.0f, 1.0f);
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
    if (show_grid && grid_size >= 4.0f) {
      const float x0 = std::floor(cam_x / grid_size) * grid_size;
      const float x1 = cam_x + win_w / cam_zoom;
      const float y0 = std::floor(cam_y / grid_size) * grid_size;
      const float y1 = cam_y + win_h / cam_zoom;
      const engine::renderer::Color grid_col(0.18f, 0.20f, 0.26f, 0.6f);
      for (float gx = x0; gx <= x1; gx += grid_size) {
        engine::renderer::PrimitiveRenderer::DrawLine(gx, y0, gx, y1, grid_col, 1.0f);
      }
      for (float gy = y0; gy <= y1; gy += grid_size) {
        engine::renderer::PrimitiveRenderer::DrawLine(x0, gy, x1, gy, grid_col, 1.0f);
      }
    }
    registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
        [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
            engine::ecs::SpriteComponent& sp) {
          const float w = sp.size.x * tf.scale.x;
          const float h = sp.size.y * tf.scale.y;
          if (sp.texture && sp.texture->IsLoaded()) {
            if (is_playing) {
              sp.animation.Update(dt);
            }
            engine::math::Vector2 uv0, uv1;
            sp.animation.GetFrameUVs(&uv0, &uv1);
            engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
                tf.position, {w, h}, sp.texture, uv0, uv1, tf.rotation_radians, sp.color);
          } else {
            engine::renderer::PrimitiveRenderer::DrawRotatedQuad(tf.position, {w, h},
                                                                 tf.rotation_radians, sp.color);
          }
          if (eid == selected) {
            engine::renderer::PrimitiveRenderer::DrawRectOutline(
                tf.position.x - 2.0f, tf.position.y - 2.0f, w + 4.0f, h + 4.0f,
                engine::renderer::Color::Yellow(), 2.0f);
          }
        });
    // Draw green BoxCollider2D gizmos
    registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>().Each(
        [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
            const engine::ecs::BoxCollider2DComponent& bc) {
          engine::renderer::PrimitiveRenderer::DrawRectOutline(
              tf.position.x + bc.offset.x, tf.position.y + bc.offset.y, bc.size.x, bc.size.y,
              engine::renderer::Color(0.2f, 0.95f, 0.35f, 0.85f), 1.5f);
        });
    if (is_playing) {
      registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent>().Each(
          [&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
              engine::ecs::RigidBody2DComponent& rb) {
            if (!rb.is_kinematic) {
              rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
              tf.position.x += rb.velocity.x * dt;
              tf.position.y += rb.velocity.y * dt;
            }
          });
      engine::scripting::ScriptSystem::Update(registry, lua_vm, dt);
      registry.FlushDestroyed();
    }
    engine::renderer::PrimitiveRenderer::EndBatch();

    ImGuiID dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(),
                                                        ImGuiDockNodeFlags_PassthruCentralNode);
    if (!layout_initialized) {
      layout_initialized = true;
      ImGui::DockBuilderRemoveNode(dockspace_id);
      ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
      ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->Size);

      ImGuiID dock_main = dockspace_id;
      ImGuiID dock_left =
          ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Left, 0.20f, nullptr, &dock_main);
      ImGuiID dock_right =
          ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Right, 0.28f, nullptr, &dock_main);
      ImGuiID dock_bottom =
          ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Down, 0.25f, nullptr, &dock_main);

      ImGui::DockBuilderDockWindow("Scene Hierarchy", dock_left);
      ImGui::DockBuilderDockWindow("Inspector", dock_right);
      ImGui::DockBuilderDockWindow("Assets & Console", dock_bottom);
      ImGui::DockBuilderFinish(dockspace_id);
    }

    if (ImGui::BeginMainMenuBar()) {
      static char scene_path_buf[256] = "";
      if (scene_path_buf[0] == '\0') {
        const std::string def_scene =
            (std::filesystem::temp_directory_path() / "age_editor.scene").string();
        std::snprintf(scene_path_buf, sizeof(scene_path_buf), "%s", def_scene.c_str());
      }
      if (ImGui::BeginMenu("File")) {
        ImGui::InputText("Scene Path", scene_path_buf, sizeof(scene_path_buf));
        if (ImGui::MenuItem("New Scene")) {
          registry = engine::ecs::Registry();
          selected = engine::ecs::kNullEntity;
        }
        if (ImGui::MenuItem("Save Scene")) {
          engine::serialization::SceneSerializer::Save(scene_path_buf, registry);
        }
        if (ImGui::MenuItem("Load Scene")) {
          engine::serialization::SceneSerializer::Load(scene_path_buf, registry, &selected);
        }
        ImGui::EndMenu();
      }
      ImGui::Separator();
      if (ImGui::Button("Play Showcase Game")) {
        (void)std::system("./build/demos/age_runtime demos/showcase_game/project.age &");
      }
      ImGui::SameLine();
      if (ImGui::Button("Play")) {
        const std::string play_scene =
            (std::filesystem::temp_directory_path() / "age_editor_play.scene").string();
        engine::serialization::SceneSerializer::Save(play_scene, registry);
        const std::string cmd = "./build/demos/age_runtime --scene \"" + play_scene + "\" &";
        (void)std::system(cmd.c_str());
      }
      ImGui::Text("  Mode: 2D  |  Zoom: %.2fx", cam_zoom);
      ImGui::Separator();
      ImGui::Checkbox("Grid", &show_grid);
      ImGui::Checkbox("Snap", &snap_to_grid);
      ImGui::SetNextItemWidth(60.0f);
      ImGui::DragFloat("##GridSize", &grid_size, 1.0f, 8.0f, 128.0f, "%.0fpx");
      ImGui::EndMainMenuBar();
    }

    editor::DrawHierarchyPanel(state);
    editor::DrawInspectorPanel(state);
    editor::DrawSpriteEditorPanel(state);

    if (is_playing) {
      const std::string gs = lua_vm.GetGlobalString("game_state", "playing");
      if (gs == "title") {
        ImGui::SetNextWindowPos(ImVec2(win_w * 0.5f - 160.0f, win_h * 0.5f - 80.0f));
        ImGui::SetNextWindowSize(ImVec2(320, 160));
        ImGui::Begin("Title Screen", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
        ImGui::Text("SHOWCASE PLATFORMER");
        ImGui::Text("A/D: Move | Space: Jump");
        if (ImGui::Button("START GAME", ImVec2(-1, 40))) {
          lua_vm.ExecuteString("game_state = 'playing'");
        }
        ImGui::End();
      } else if (gs == "win" || gs == "loss") {
        ImGui::SetNextWindowPos(ImVec2(win_w * 0.5f - 150.0f, win_h * 0.5f - 70.0f));
        ImGui::SetNextWindowSize(ImVec2(300, 140));
        ImGui::Begin(gs == "win" ? "VICTORY!" : "GAME OVER", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
        ImGui::Text(gs == "win" ? "You cleared all levels!" : "You hit an enemy!");
        if (ImGui::Button("Play Again", ImVec2(-1, 36))) {
          engine::serialization::SceneSerializer::Load("demos/editor/level1.scene", registry,
                                                       &selected);
          lua_vm.ExecuteString("game_state = 'playing'; current_level = 1");
        }
        ImGui::End();
      } else {
        const std::string next_lvl = lua_vm.GetGlobalString("load_next_level", "");
        if (!next_lvl.empty()) {
          engine::serialization::SceneSerializer::Load(next_lvl, registry, &selected);
          lua_vm.ExecuteString("load_next_level = ''");
        }
      }
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    window->OnUpdate();
    ++frame;
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  engine::core::Log::SetSink(nullptr);
  engine::renderer::PrimitiveRenderer::Shutdown();
  engine::audio::AudioEngine::Shutdown();
  std::cout << "Editor completed (" << frame << " frames)." << std::endl;
  return 0;
}
