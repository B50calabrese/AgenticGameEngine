#include "engine/engine.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#include "asset_browser_panel.h"
#include "editor_state.h"
#include "hierarchy_panel.h"
#include "inspector_panel.h"
#include "sprite_editor_panel.h"
#include "viewport_panel.h"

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
  state.asset_root = std::filesystem::is_directory("demos") ? std::filesystem::path("demos")
                                                            : std::filesystem::current_path();
  state.asset_current_dir = state.asset_root;
  state.play_snapshot_path =
      (std::filesystem::temp_directory_path() / "age_editor_snapshot.scene").string();

  engine::renderer::FramebufferSpecification fbo_spec;
  fbo_spec.width = 960;
  fbo_spec.height = 540;
  state.scene_fbo = engine::renderer::Framebuffer::Create(fbo_spec);
  state.game_fbo = engine::renderer::Framebuffer::Create(fbo_spec);

  auto hero = state.registry.CreateEntity();
  state.registry.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
  state.registry.AddComponent<engine::ecs::Transform2DComponent>(
      hero, engine::math::Vector2(-24.0f, -24.0f));
  state.registry.AddComponent<engine::ecs::SpriteComponent>(
      hero, engine::math::Vector2(48.0f, 48.0f), engine::renderer::Color::Green());
  state.selected = hero;

  auto cam_ent = state.registry.CreateEntity();
  state.registry.AddComponent<engine::ecs::TagComponent>(cam_ent, "Main Camera");
  auto& main_cam = state.registry.AddComponent<engine::renderer::Camera2DComponent>(cam_ent);
  main_cam.position = {0.0f, 0.0f};
  main_cam.zoom = 1.0f;

  state.lua_vm.RegisterEngineBindings();
  state.lua_vm.BindRegistry(&state.registry);
  engine::core::Clock clock;

  engine::core::Log::SetSink([&](engine::core::LogLevel lvl, std::string_view msg) {
    const char* prefix = "[INFO] ";
    if (lvl == engine::core::LogLevel::kWarn) {
      prefix = "[WARN] ";
    } else if (lvl == engine::core::LogLevel::kError) {
      prefix = "[ERROR] ";
    }
    state.console_logs.push_back(std::string(prefix) + std::string(msg));
    if (state.console_logs.size() > 200) {
      state.console_logs.erase(state.console_logs.begin());
    }
  });

  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();

    if (state.is_playing) {
      engine::renderer::Camera2DSystem::Update(state.registry, dt);
      state.registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent>()
          .Each([&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
                    engine::ecs::RigidBody2DComponent& rb) {
            if (!rb.is_kinematic) {
              rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
              tf.position.x += rb.velocity.x * dt;
              tf.position.y += rb.velocity.y * dt;
            }
          });
      engine::scripting::ScriptSystem::Update(state.registry, state.lua_vm, dt);
      state.registry.FlushDestroyed();
    }

    // Render offscreen Scene & Game viewports before starting ImGui frame
    editor::RenderSceneToFramebuffer(state, dt);
    editor::RenderGameToFramebuffer(state, dt);

    // Restore backbuffer viewport & clear before ImGui rendering
    engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.09f, 0.12f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGuiID dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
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
          ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Down, 0.28f, nullptr, &dock_main);

      ImGui::DockBuilderDockWindow("Scene Hierarchy", dock_left);
      ImGui::DockBuilderDockWindow("Inspector", dock_right);
      ImGui::DockBuilderDockWindow("Asset Browser", dock_bottom);
      ImGui::DockBuilderDockWindow("Console & Sprite Editor", dock_bottom);
      ImGui::DockBuilderDockWindow("Scene", dock_main);
      ImGui::DockBuilderDockWindow("Game", dock_main);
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
          state.registry = engine::ecs::Registry();
          state.selected = engine::ecs::kNullEntity;
        }
        if (ImGui::MenuItem("Save Scene")) {
          engine::serialization::SceneSerializer::Save(scene_path_buf, state.registry);
        }
        if (ImGui::MenuItem("Load Scene")) {
          engine::serialization::SceneSerializer::Load(scene_path_buf, state.registry,
                                                       &state.selected);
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
        const std::string cmd = "./build/demos/age_runtime --scene \"" + play_scene + "\" &";
        (void)std::system(cmd.c_str());
      }
      ImGui::SameLine();
      if (ImGui::Button("Play Showcase Game")) {
        (void)std::system("./build/demos/age_runtime demos/showcase_game/project.age &");
      }

      ImGui::Text("  |  Zoom: %.2fx", state.cam_zoom);
      ImGui::Separator();
      ImGui::Checkbox("Grid", &state.show_grid);
      ImGui::Checkbox("Snap", &state.snap_to_grid);
      ImGui::SetNextItemWidth(60.0f);
      ImGui::DragFloat("##GridSize", &state.grid_size, 1.0f, 8.0f, 128.0f, "%.0fpx");
      ImGui::EndMainMenuBar();
    }

    editor::DrawSceneViewportPanel(state);
    editor::DrawGameViewportPanel(state);
    editor::DrawHierarchyPanel(state);
    editor::DrawInspectorPanel(state);
    editor::DrawAssetBrowserPanel(state);
    editor::DrawSpriteEditorPanel(state);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    window->OnUpdate();
    ++frame;
  }

  state.scene_fbo.reset();
  state.game_fbo.reset();

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  engine::core::Log::SetSink(nullptr);
  engine::renderer::PrimitiveRenderer::Shutdown();
  engine::audio::AudioEngine::Shutdown();
  std::cout << "Editor completed (" << frame << " frames)." << std::endl;
  return 0;
}
