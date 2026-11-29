#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "engine/engine.h"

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

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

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

  engine::ecs::Registry registry;
  auto hero = registry.CreateEntity();
  registry.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      hero, engine::math::Vector2(480.0f, 270.0f));
  registry.AddComponent<engine::ecs::SpriteComponent>(
      hero, engine::math::Vector2(48.0f, 48.0f),
      engine::renderer::Color::Green());

  engine::ecs::EntityId selected = hero;
  bool is_playing = false;

  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.09f, 0.12f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    // Render 2D world entities
    engine::renderer::PrimitiveRenderer::BeginBatch(
        static_cast<float>(window->GetWidth()),
        static_cast<float>(window->GetHeight()));
    registry
        .GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::SpriteComponent>()
        .Each([&](engine::ecs::EntityId eid,
                  const engine::ecs::Transform2DComponent& tf,
                  const engine::ecs::SpriteComponent& sp) {
          const float w = sp.size.x * tf.scale.x;
          const float h = sp.size.y * tf.scale.y;
          if (sp.texture && sp.texture->IsLoaded()) {
            engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
                tf.position, {w, h}, sp.texture, tf.rotation_radians, sp.color);
          } else {
            engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
                tf.position, {w, h}, tf.rotation_radians, sp.color);
          }
          if (eid == selected) {
            engine::renderer::PrimitiveRenderer::DrawRectOutline(
                tf.position.x - 2.0f, tf.position.y - 2.0f, w + 4.0f, h + 4.0f,
                engine::renderer::Color::Yellow(), 2.0f);
          }
        });
    engine::renderer::PrimitiveRenderer::EndBatch();

    // ImGui Frame
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGuiID dockspace_id = ImGui::DockSpaceOverViewport(
        0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
    if (!layout_initialized) {
      layout_initialized = true;
      ImGui::DockBuilderRemoveNode(dockspace_id);
      ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
      ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->Size);

      ImGuiID dock_main = dockspace_id;
      ImGuiID dock_left = ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Left,
                                                      0.20f, nullptr, &dock_main);
      ImGuiID dock_right = ImGui::DockBuilderSplitNode(
          dock_main, ImGuiDir_Right, 0.28f, nullptr, &dock_main);
      ImGuiID dock_bottom = ImGui::DockBuilderSplitNode(
          dock_main, ImGuiDir_Down, 0.25f, nullptr, &dock_main);

      ImGui::DockBuilderDockWindow("Scene Hierarchy", dock_left);
      ImGui::DockBuilderDockWindow("Inspector", dock_right);
      ImGui::DockBuilderDockWindow("Assets & Console", dock_bottom);
      ImGui::DockBuilderFinish(dockspace_id);
    }

    if (ImGui::BeginMainMenuBar()) {
      if (ImGui::BeginMenu("File")) {
        ImGui::MenuItem("New Scene");
        ImGui::MenuItem("Save Scene");
        ImGui::EndMenu();
      }
      ImGui::Separator();
      if (ImGui::Button(is_playing ? "Stop" : "Play")) {
        is_playing = !is_playing;
      }
      ImGui::Text("  Mode: 2D");
      ImGui::EndMainMenuBar();
    }

    // Scene Hierarchy
    ImGui::Begin("Scene Hierarchy");
    if (ImGui::Button("+ Create Entity")) {
      auto e = registry.CreateEntity();
      registry.AddComponent<engine::ecs::TagComponent>(
          e, "Entity_" + std::to_string(engine::ecs::EntityIndex(e)));
      registry.AddComponent<engine::ecs::Transform2DComponent>(
          e, engine::math::Vector2(300.0f, 300.0f));
      registry.AddComponent<engine::ecs::SpriteComponent>(
          e, engine::math::Vector2(40.0f, 40.0f),
          engine::renderer::Color::Cyan());
      selected = e;
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete") && registry.IsAlive(selected)) {
      registry.QueueDestroy(selected);
      registry.FlushDestroyed();
      selected = engine::ecs::kNullEntity;
    }
    ImGui::Separator();
    registry.GetView<engine::ecs::TagComponent>().Each(
        [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
          if (ImGui::Selectable(tag.tag.c_str(), eid == selected)) {
            selected = eid;
          }
        });
    ImGui::End();

    // Inspector
    ImGui::Begin("Inspector");
    if (registry.IsAlive(selected)) {
      if (auto* tag =
              registry.TryGetComponent<engine::ecs::TagComponent>(selected)) {
        char name_buf[128] = {};
        std::snprintf(name_buf, sizeof(name_buf), "%s", tag->tag.c_str());
        if (ImGui::InputText("Name", name_buf, sizeof(name_buf))) {
          tag->tag = name_buf;
        }
      }
      ImGui::Separator();
      if (auto* tf =
              registry.TryGetComponent<engine::ecs::Transform2DComponent>(
                  selected)) {
        if (ImGui::CollapsingHeader("Transform2D",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::DragFloat2("Position", &tf->position.x, 1.0f);
          ImGui::DragFloat2("Scale", &tf->scale.x, 0.05f, 0.1f, 10.0f);
          ImGui::DragFloat("Rotation", &tf->rotation_radians, 0.02f);
          if (ImGui::SmallButton("Remove Transform2D")) {
            registry.RemoveComponent<engine::ecs::Transform2DComponent>(selected);
          }
        }
      }
      if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(
              selected)) {
        if (ImGui::CollapsingHeader("Sprite",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::DragFloat2("Size", &sp->size.x, 1.0f, 1.0f, 512.0f);
          ImGui::ColorEdit4("Color", &sp->color.r);
          static char tex_buf[256] = "demos/sprite_anim_demo/hero_run.png";
          ImGui::InputText("Texture", tex_buf, sizeof(tex_buf));
          ImGui::SameLine();
          if (ImGui::Button("Load")) {
            sp->texture = engine::renderer::Texture2D::Create(tex_buf);
          }
          if (ImGui::SmallButton("Remove Sprite")) {
            registry.RemoveComponent<engine::ecs::SpriteComponent>(selected);
          }
        }
      }
      if (auto* sc = registry.TryGetComponent<engine::ecs::ScriptComponent>(
              selected)) {
        if (ImGui::CollapsingHeader("Script (Lua)",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          if (sc->script_path.empty()) {
            sc->script_path = "/tmp/age_editor_script.lua";
          }
          char script_buf[256] = {};
          std::snprintf(script_buf, sizeof(script_buf), "%s",
                        sc->script_path.c_str());
          if (ImGui::InputText("Script Path", script_buf, sizeof(script_buf))) {
            sc->script_path = script_buf;
            sc->initialized = false;
          }

          static char code_buf[4096] =
              "function on_create()\n  engine.log('Hello from Editor Lua!')\nend\n"
              "function on_update()\n  -- runs each frame in Play mode\nend\n";
          static std::string validation_msg = "Not validated yet";
          static bool validation_ok = true;

          if (ImGui::Button("Load File")) {
            std::ifstream in(sc->script_path);
            if (in) {
              std::ostringstream ss;
              ss << in.rdbuf();
              std::snprintf(code_buf, sizeof(code_buf), "%s",
                            ss.str().c_str());
              validation_msg = "Loaded from disk";
              validation_ok = true;
            } else {
              validation_msg = "File not found";
              validation_ok = false;
            }
          }
          ImGui::SameLine();
          if (ImGui::Button("Validate")) {
            engine::scripting::LuaState test_vm;
            test_vm.RegisterEngineBindings();
            std::string err;
            if (test_vm.ExecuteString(code_buf, &err)) {
              validation_msg = "Valid Lua!";
              validation_ok = true;
            } else {
              validation_msg = err;
              validation_ok = false;
            }
          }
          ImGui::SameLine();
          if (ImGui::Button("Save & Reload")) {
            std::ofstream out(sc->script_path);
            if (out) {
              out << code_buf;
              sc->initialized = false;
              validation_msg = "Saved & queued for hot-reload";
              validation_ok = true;
            }
          }

          ImGui::InputTextMultiline("##LuaSource", code_buf, sizeof(code_buf),
                                    ImVec2(-FLT_MIN, 160.0f));
          ImGui::TextColored(validation_ok ? ImVec4(0.3f, 0.9f, 0.4f, 1.0f)
                                           : ImVec4(0.95f, 0.3f, 0.3f, 1.0f),
                             "%s", validation_msg.c_str());

          if (ImGui::SmallButton("Remove Script")) {
            registry.RemoveComponent<engine::ecs::ScriptComponent>(selected);
          }
        }
      }

      ImGui::Separator();
      if (ImGui::Button("+ Add Component")) {
        ImGui::OpenPopup("AddComponentPopup");
      }
      if (ImGui::BeginPopup("AddComponentPopup")) {
        if (!registry.HasComponent<engine::ecs::Transform2DComponent>(selected) &&
            ImGui::MenuItem("Transform2D")) {
          registry.AddComponent<engine::ecs::Transform2DComponent>(selected);
        }
        if (!registry.HasComponent<engine::ecs::SpriteComponent>(selected) &&
            ImGui::MenuItem("Sprite")) {
          registry.AddComponent<engine::ecs::SpriteComponent>(selected);
        }
        if (!registry.HasComponent<engine::ecs::ScriptComponent>(selected) &&
            ImGui::MenuItem("Script (Lua)")) {
          registry.AddComponent<engine::ecs::ScriptComponent>(selected);
        }
        ImGui::EndPopup();
      }
    } else {
      ImGui::TextDisabled("No entity selected.");
    }
    ImGui::End();

    // Asset Browser & Console
    ImGui::Begin("Assets & Console");
    ImGui::Text("Assets: hero_run.png, enemy_run.png, Quicksand-Regular.ttf");
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    window->OnUpdate();
    ++frame;
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Editor completed (" << frame << " frames)." << std::endl;
  return 0;
}
