#include "editor_app.h"

#include <filesystem>
#include <iostream>
#include <string>

#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#include "asset_browser_panel.h"
#include "hierarchy_panel.h"
#include "inspector_panel.h"
#include "menu_bar.h"
#include "sprite_editor_panel.h"
#include "viewport_panel.h"

namespace editor {

EditorApp::~EditorApp() {
  Shutdown();
}

bool EditorApp::Initialize() {
  if (initialized_) {
    return true;
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - 2D Editor";
  props.width = 1280;
  props.height = 720;
  window_ = engine::platform::Window::Create(props);
  if (!window_) {
    return false;
  }

  engine::audio::AudioEngine::Initialize();
  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window_->GetWidth(), window_->GetHeight());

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

  GLFWwindow* native_win = static_cast<GLFWwindow*>(window_->GetNativeWindow());
  ImGui_ImplGlfw_InitForOpenGL(native_win, true);
  ImGui_ImplOpenGL3_Init("#version 330");
  imgui_initialized_ = true;

  state_.asset_root = std::filesystem::is_directory("demos") ? std::filesystem::path("demos")
                                                             : std::filesystem::current_path();
  state_.asset_current_dir = state_.asset_root;
  state_.play_snapshot_path =
      (std::filesystem::temp_directory_path() / "age_editor_snapshot.scene").string();

  engine::renderer::FramebufferSpecification fbo_spec;
  fbo_spec.width = 960;
  fbo_spec.height = 540;
  state_.scene_fbo = engine::renderer::Framebuffer::Create(fbo_spec);
  state_.game_fbo = engine::renderer::Framebuffer::Create(fbo_spec);

  SetupDefaultScene();

  state_.lua_vm.RegisterEngineBindings();
  state_.lua_vm.BindRegistry(&state_.registry);

  engine::core::Log::SetSink([this](engine::core::LogLevel lvl, std::string_view msg) {
    const char* prefix = "[INFO] ";
    if (lvl == engine::core::LogLevel::kWarn) {
      prefix = "[WARN] ";
    } else if (lvl == engine::core::LogLevel::kError) {
      prefix = "[ERROR] ";
    }
    state_.console_logs.push_back(std::string(prefix) + std::string(msg));
    if (state_.console_logs.size() > 200) {
      state_.console_logs.erase(state_.console_logs.begin());
    }
  });

  initialized_ = true;
  return true;
}

void EditorApp::SetupDefaultScene() {
  auto hero = state_.registry.CreateEntity();
  state_.registry.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
  state_.registry.AddComponent<engine::ecs::Transform2DComponent>(
      hero, engine::math::Vector2(-24.0f, -24.0f));
  state_.registry.AddComponent<engine::ecs::SpriteComponent>(
      hero, engine::math::Vector2(48.0f, 48.0f), engine::renderer::Color::Green());
  state_.selected = hero;

  auto cam_ent = state_.registry.CreateEntity();
  state_.registry.AddComponent<engine::ecs::TagComponent>(cam_ent, "Main Camera");
  auto& main_cam = state_.registry.AddComponent<engine::renderer::Camera2DComponent>(cam_ent);
  main_cam.position = {0.0f, 0.0f};
  main_cam.zoom = 1.0f;
}

void EditorApp::StepSimulation(float dt) {
  if (!state_.is_playing) {
    return;
  }
  engine::renderer::Camera2DSystem::Update(state_.registry, dt);
  state_.registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::RigidBody2DComponent>()
      .Each([&](engine::ecs::EntityId, engine::ecs::Transform2DComponent& tf,
                engine::ecs::RigidBody2DComponent& rb) {
        if (!rb.is_kinematic) {
          rb.velocity.y -= 400.0f * rb.gravity_scale * dt;
          tf.position.x += rb.velocity.x * dt;
          tf.position.y += rb.velocity.y * dt;
        }
      });
  engine::scripting::ScriptSystem::Update(state_.registry, state_.lua_vm, dt);
  state_.registry.FlushDestroyed();
}

void EditorApp::SetupDefaultLayout(unsigned int dockspace_id) {
  if (layout_initialized_) {
    return;
  }
  layout_initialized_ = true;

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

int EditorApp::Run(int max_frames) {
  if (!initialized_ && !Initialize()) {
    return 1;
  }

  engine::core::Clock clock;
  int frame = 0;

  while (!window_->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    StepSimulation(dt);

    RenderSceneToFramebuffer(state_, dt);
    RenderGameToFramebuffer(state_, dt);

    engine::renderer::RenderCommand::SetViewport(0, 0, window_->GetWidth(), window_->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.09f, 0.12f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImGuiID dockspace_id = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
    SetupDefaultLayout(dockspace_id);

    DrawMainMenuBar(state_);
    DrawSceneViewportPanel(state_);
    DrawGameViewportPanel(state_);
    DrawHierarchyPanel(state_);
    DrawInspectorPanel(state_);
    DrawAssetBrowserPanel(state_);
    DrawSpriteEditorPanel(state_);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    window_->OnUpdate();
    ++frame;
  }

  std::cout << "Editor completed (" << frame << " frames)." << std::endl;
  Shutdown();
  return 0;
}

void EditorApp::Shutdown() {
  if (!initialized_ && !window_) {
    return;
  }

  // Release GPU framebuffers before tearing down the OpenGL context.
  state_.scene_fbo.reset();
  state_.game_fbo.reset();

  if (imgui_initialized_) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    imgui_initialized_ = false;
  }

  engine::core::Log::SetSink(nullptr);
  if (initialized_) {
    engine::renderer::PrimitiveRenderer::Shutdown();
    engine::audio::AudioEngine::Shutdown();
    initialized_ = false;
  }

  window_.reset();
}

}  // namespace editor
