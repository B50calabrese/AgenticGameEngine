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

namespace {

void SaveSceneToFile(const std::string& path, engine::ecs::Registry& registry) {
  engine::serialization::SaveState save;
  int idx = 0;
  registry.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        const std::string p = "e" + std::to_string(idx) + ".";
        save.SetString(p + "tag", tag.tag);
        if (auto* tf =
                registry.TryGetComponent<engine::ecs::Transform2DComponent>(
                    eid)) {
          save.SetBool(p + "has_tf", true);
          save.SetFloat(p + "px", tf->position.x);
          save.SetFloat(p + "py", tf->position.y);
          save.SetFloat(p + "sx", tf->scale.x);
          save.SetFloat(p + "sy", tf->scale.y);
          save.SetFloat(p + "rot", tf->rotation_radians);
        }
        if (auto* sp =
                registry.TryGetComponent<engine::ecs::SpriteComponent>(eid)) {
          save.SetBool(p + "has_sp", true);
          save.SetFloat(p + "sw", sp->size.x);
          save.SetFloat(p + "sh", sp->size.y);
          save.SetFloat(p + "cr", sp->color.r);
          save.SetFloat(p + "cg", sp->color.g);
          save.SetFloat(p + "cb", sp->color.b);
          save.SetFloat(p + "ca", sp->color.a);
          if (sp->texture && !sp->texture->GetPath().empty()) {
            save.SetString(p + "tex", sp->texture->GetPath());
          }
          save.SetInt(p + "af", sp->animation.frame_count);
          save.SetFloat(p + "afps", sp->animation.fps);
        }
        if (auto* sc =
                registry.TryGetComponent<engine::ecs::ScriptComponent>(eid)) {
          save.SetBool(p + "has_sc", true);
          save.SetString(p + "script", sc->script_path);
        }
        if (auto* au =
                registry.TryGetComponent<engine::ecs::AudioSourceComponent>(
                    eid)) {
          save.SetBool(p + "has_au", true);
          save.SetString(p + "sound", au->sound_path);
          save.SetFloat(p + "vol", au->volume);
          save.SetBool(p + "loop", au->loop);
          save.SetBool(p + "pos", au->play_on_start);
        }
        if (auto* rb =
                registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(
                    eid)) {
          save.SetBool(p + "has_rb", true);
          save.SetFloat(p + "vx", rb->velocity.x);
          save.SetFloat(p + "vy", rb->velocity.y);
          save.SetFloat(p + "grav", rb->gravity_scale);
          save.SetFloat(p + "drag", rb->drag);
          save.SetBool(p + "kin", rb->is_kinematic);
        }
        if (auto* bc =
                registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(
                    eid)) {
          save.SetBool(p + "has_bc", true);
          save.SetFloat(p + "cw", bc->size.x);
          save.SetFloat(p + "ch", bc->size.y);
          save.SetFloat(p + "cox", bc->offset.x);
          save.SetFloat(p + "coy", bc->offset.y);
          save.SetBool(p + "trig", bc->is_trigger);
        }
        if (auto* hp =
                registry.TryGetComponent<engine::ecs::HealthComponent>(eid)) {
          save.SetBool(p + "has_hp", true);
          save.SetFloat(p + "hp", hp->hp);
          save.SetFloat(p + "mhp", hp->max_hp);
        }
        ++idx;
      });
  save.SetInt("count", idx);
  if (save.SaveToFile(path)) {
    ENGINE_LOG_INFO(std::string("Scene saved to ") + path);
  }
}

void LoadSceneFromFile(const std::string& path, engine::ecs::Registry& registry,
                       engine::ecs::EntityId* out_selected) {
  engine::serialization::SaveState save;
  if (!save.LoadFromFile(path)) {
    ENGINE_LOG_ERROR(std::string("Failed to load scene: ") + path);
    return;
  }
  registry = engine::ecs::Registry();
  *out_selected = engine::ecs::kNullEntity;
  const int count = save.GetInt("count", 0);
  for (int i = 0; i < count; ++i) {
    const std::string p = "e" + std::to_string(i) + ".";
    auto eid = registry.CreateEntity();
    if (*out_selected == engine::ecs::kNullEntity) {
      *out_selected = eid;
    }
    registry.AddComponent<engine::ecs::TagComponent>(
        eid, save.GetString(p + "tag", "Entity"));
    if (save.GetBool(p + "has_tf", false)) {
      auto& tf = registry.AddComponent<engine::ecs::Transform2DComponent>(eid);
      tf.position.x = save.GetFloat(p + "px", 0.0f);
      tf.position.y = save.GetFloat(p + "py", 0.0f);
      tf.scale.x = save.GetFloat(p + "sx", 1.0f);
      tf.scale.y = save.GetFloat(p + "sy", 1.0f);
      tf.rotation_radians = save.GetFloat(p + "rot", 0.0f);
    }
    if (save.GetBool(p + "has_sp", false)) {
      auto& sp = registry.AddComponent<engine::ecs::SpriteComponent>(eid);
      sp.size.x = save.GetFloat(p + "sw", 32.0f);
      sp.size.y = save.GetFloat(p + "sh", 32.0f);
      sp.color.r = save.GetFloat(p + "cr", 1.0f);
      sp.color.g = save.GetFloat(p + "cg", 1.0f);
      sp.color.b = save.GetFloat(p + "cb", 1.0f);
      sp.color.a = save.GetFloat(p + "ca", 1.0f);
      const std::string tex = save.GetString(p + "tex", "");
      if (!tex.empty()) {
        sp.texture = engine::renderer::Texture2D::Create(tex);
      }
      sp.animation.frame_count = save.GetInt(p + "af", 1);
      sp.animation.fps = save.GetFloat(p + "afps", 8.0f);
    }
    if (save.GetBool(p + "has_sc", false)) {
      auto& sc = registry.AddComponent<engine::ecs::ScriptComponent>(eid);
      sc.script_path = save.GetString(p + "script", "");
    }
    if (save.GetBool(p + "has_au", false)) {
      auto& au = registry.AddComponent<engine::ecs::AudioSourceComponent>(eid);
      au.sound_path = save.GetString(p + "sound", "sfx/click.wav");
      au.volume = save.GetFloat(p + "vol", 1.0f);
      au.loop = save.GetBool(p + "loop", false);
      au.play_on_start = save.GetBool(p + "pos", false);
    }
    if (save.GetBool(p + "has_rb", false)) {
      auto& rb = registry.AddComponent<engine::ecs::RigidBody2DComponent>(eid);
      rb.velocity.x = save.GetFloat(p + "vx", 0.0f);
      rb.velocity.y = save.GetFloat(p + "vy", 0.0f);
      rb.gravity_scale = save.GetFloat(p + "grav", 0.0f);
      rb.drag = save.GetFloat(p + "drag", 0.0f);
      rb.is_kinematic = save.GetBool(p + "kin", false);
    }
    if (save.GetBool(p + "has_bc", false)) {
      auto& bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(eid);
      bc.size.x = save.GetFloat(p + "cw", 32.0f);
      bc.size.y = save.GetFloat(p + "ch", 32.0f);
      bc.offset.x = save.GetFloat(p + "cox", 0.0f);
      bc.offset.y = save.GetFloat(p + "coy", 0.0f);
      bc.is_trigger = save.GetBool(p + "trig", false);
    }
    if (save.GetBool(p + "has_hp", false)) {
      auto& hp = registry.AddComponent<engine::ecs::HealthComponent>(eid);
      hp.hp = save.GetFloat(p + "hp", 100.0f);
      hp.max_hp = save.GetFloat(p + "mhp", 100.0f);
    }
  }
  ENGINE_LOG_INFO(std::string("Scene loaded from ") + path);
}

}  // namespace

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
      hero, engine::math::Vector2(0.0f, 0.0f));
  registry.AddComponent<engine::ecs::SpriteComponent>(
      hero, engine::math::Vector2(48.0f, 48.0f),
      engine::renderer::Color::Green());

  engine::ecs::EntityId selected = hero;
  bool is_playing = false;
  bool is_dragging_entity = false;
  bool show_grid = true;
  bool snap_to_grid = true;
  float grid_size = 32.0f;
  float cam_x = -640.0f;
  float cam_y = -360.0f;
  float cam_zoom = 1.0f;
  engine::scripting::LuaState lua_vm;
  lua_vm.RegisterEngineBindings();
  lua_vm.BindRegistry(&registry);
  std::unordered_map<engine::ecs::EntityId, engine::ecs::Transform2DComponent>
      play_snapshot;
  engine::core::Clock clock;
  std::vector<std::string> console_logs;
  engine::core::Log::SetSink(
      [&](engine::core::LogLevel lvl, std::string_view msg) {
        const char* prefix = "[INFO] ";
        if (lvl == engine::core::LogLevel::kWarn) prefix = "[WARN] ";
        else if (lvl == engine::core::LogLevel::kError) prefix = "[ERROR] ";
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
        registry
            .GetView<engine::ecs::Transform2DComponent,
                     engine::ecs::SpriteComponent>()
            .Each([&](engine::ecs::EntityId eid,
                      const engine::ecs::Transform2DComponent& tf,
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
        if (auto* tf =
                registry.TryGetComponent<engine::ecs::Transform2DComponent>(
                    selected)) {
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
        cam_x, cam_x + win_w / cam_zoom, cam_y, cam_y + win_h / cam_zoom, -1.0f,
        1.0f);
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
    if (show_grid && grid_size >= 4.0f) {
      const float x0 = std::floor(cam_x / grid_size) * grid_size;
      const float x1 = cam_x + win_w / cam_zoom;
      const float y0 = std::floor(cam_y / grid_size) * grid_size;
      const float y1 = cam_y + win_h / cam_zoom;
      const engine::renderer::Color grid_col(0.18f, 0.20f, 0.26f, 0.6f);
      for (float gx = x0; gx <= x1; gx += grid_size) {
        engine::renderer::PrimitiveRenderer::DrawLine(gx, y0, gx, y1, grid_col,
                                                      1.0f);
      }
      for (float gy = y0; gy <= y1; gy += grid_size) {
        engine::renderer::PrimitiveRenderer::DrawLine(x0, gy, x1, gy, grid_col,
                                                      1.0f);
      }
    }
    registry
        .GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::SpriteComponent>()
        .Each([&](engine::ecs::EntityId eid,
                  const engine::ecs::Transform2DComponent& tf,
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
                tf.position, {w, h}, sp.texture, uv0, uv1, tf.rotation_radians,
                sp.color);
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
    // Draw green BoxCollider2D gizmos
    registry
        .GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::BoxCollider2DComponent>()
        .Each([&](engine::ecs::EntityId,
                  const engine::ecs::Transform2DComponent& tf,
                  const engine::ecs::BoxCollider2DComponent& bc) {
          engine::renderer::PrimitiveRenderer::DrawRectOutline(
              tf.position.x + bc.offset.x, tf.position.y + bc.offset.y,
              bc.size.x, bc.size.y,
              engine::renderer::Color(0.2f, 0.95f, 0.35f, 0.85f), 1.5f);
        });
    if (is_playing) {
      registry
          .GetView<engine::ecs::Transform2DComponent,
                   engine::ecs::RigidBody2DComponent>()
          .Each([&](engine::ecs::EntityId,
                    engine::ecs::Transform2DComponent& tf,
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
      static char scene_path_buf[256] = "/tmp/age_editor.scene";
      if (ImGui::BeginMenu("File")) {
        ImGui::InputText("Scene Path", scene_path_buf, sizeof(scene_path_buf));
        if (ImGui::MenuItem("New Scene")) {
          registry = engine::ecs::Registry();
          selected = engine::ecs::kNullEntity;
        }
        if (ImGui::MenuItem("Save Scene")) {
          SaveSceneToFile(scene_path_buf, registry);
        }
        if (ImGui::MenuItem("Load Scene")) {
          LoadSceneFromFile(scene_path_buf, registry, &selected);
        }
        ImGui::EndMenu();
      }
      ImGui::Separator();
      if (ImGui::Button("Play Showcase Game")) {
        (void)std::system(
            "./build/demos/age_runtime demos/showcase_game/project.age &");
      }
      ImGui::SameLine();
      if (ImGui::Button("Play")) {
        SaveSceneToFile("/tmp/age_editor_play.scene", registry);
        (void)std::system(
            "./build/demos/age_runtime --scene /tmp/age_editor_play.scene &");
      }
      ImGui::Text("  Mode: 2D  |  Zoom: %.2fx", cam_zoom);
      ImGui::Separator();
      ImGui::Checkbox("Grid", &show_grid);
      ImGui::Checkbox("Snap", &snap_to_grid);
      ImGui::SetNextItemWidth(60.0f);
      ImGui::DragFloat("##GridSize", &grid_size, 1.0f, 8.0f, 128.0f, "%.0fpx");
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
    if (ImGui::Button("Duplicate") && registry.IsAlive(selected)) {
      auto dup = registry.CreateEntity();
      if (auto* t = registry.TryGetComponent<engine::ecs::TagComponent>(selected)) {
        registry.AddComponent<engine::ecs::TagComponent>(dup, t->tag + "_Copy");
      }
      if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(selected)) {
        auto copy_tf = *tf;
        copy_tf.position.x += 32.0f;
        registry.AddComponent<engine::ecs::Transform2DComponent>(dup) = copy_tf;
      }
      if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(selected)) {
        registry.AddComponent<engine::ecs::SpriteComponent>(dup) = *sp;
      }
      if (auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(selected)) {
        registry.AddComponent<engine::ecs::RigidBody2DComponent>(dup) = *rb;
      }
      if (auto* bc = registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(selected)) {
        registry.AddComponent<engine::ecs::BoxCollider2DComponent>(dup) = *bc;
      }
      selected = dup;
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
          ImGui::SetNextItemWidth(-55.0f);
          ImGui::InputText("##Texture", tex_buf, sizeof(tex_buf));
          ImGui::SameLine();
          if (ImGui::Button("Load")) {
            sp->texture = engine::renderer::Texture2D::Create(tex_buf);
          }
          ImGui::DragInt("Anim Frames", &sp->animation.frame_count, 1, 1, 16);
          ImGui::DragFloat("Anim FPS", &sp->animation.fps, 0.5f, 1.0f, 60.0f);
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

          static int selected_template = 0;
          const char* template_names[] = {"Select Template...", "Mover (Circle)",
                                          "Log (Hello)", "Player (WASD)"};
          if (ImGui::BeginCombo("Template",
                                template_names[selected_template])) {
            if (ImGui::Selectable("Mover (Circle)",
                                  selected_template == 1)) {
              selected_template = 1;
              std::snprintf(
                  code_buf, sizeof(code_buf), "%s",
                  "t = 0\nfunction on_create()\n  engine.log('Mover ready!')\n"
                  "end\nfunction on_update()\n  t = t + dt\n"
                  "  engine.draw_circle(480 + math.sin(t * 2) * 120, 270, 20, "
                  "1, 0.8, 0.2, 1)\nend\n");
            }
            if (ImGui::IsItemHovered()) {
              ImGui::SetTooltip(
                  "Animates a yellow circle back and forth using sin(t).");
            }
            if (ImGui::Selectable("Log (Hello)", selected_template == 2)) {
              selected_template = 2;
              std::snprintf(
                  code_buf, sizeof(code_buf), "%s",
                  "function on_create()\n  engine.log('Entity created!')\nend\n"
                  "function on_update()\nend\n");
            }
            if (ImGui::IsItemHovered()) {
              ImGui::SetTooltip(
                  "Logs a message to the Console when Play mode starts.");
            }
            if (ImGui::Selectable("Player (WASD)", selected_template == 3)) {
              selected_template = 3;
              std::snprintf(
                  code_buf, sizeof(code_buf), "%s",
                  "function on_create()\n  engine.log('Player WASD ready!')\n"
                  "end\nfunction on_update()\n  local spd = 200 * dt\n"
                  "  if engine.is_key_pressed(engine.KEY_W) then engine.move(entity_id, 0, spd) end\n"
                  "  if engine.is_key_pressed(engine.KEY_S) then engine.move(entity_id, 0, -spd) end\n"
                  "  if engine.is_key_pressed(engine.KEY_A) then engine.move(entity_id, -spd, 0) end\n"
                  "  if engine.is_key_pressed(engine.KEY_D) then engine.move(entity_id, spd, 0) end\n"
                  "end\n");
            }
            if (ImGui::IsItemHovered()) {
              ImGui::SetTooltip(
                  "Moves this entity with WASD keys during Play mode.");
            }
            ImGui::EndCombo();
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

      if (auto* au = registry.TryGetComponent<engine::ecs::AudioSourceComponent>(
              selected)) {
        if (ImGui::CollapsingHeader("AudioSource",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          char audio_buf[256] = {};
          std::snprintf(audio_buf, sizeof(audio_buf), "%s",
                        au->sound_path.c_str());
          if (ImGui::InputText("Sound Path", audio_buf, sizeof(audio_buf))) {
            au->sound_path = audio_buf;
          }
          ImGui::SliderFloat("Volume", &au->volume, 0.0f, 1.0f);
          ImGui::Checkbox("Loop", &au->loop);
          ImGui::SameLine();
          ImGui::Checkbox("Play on Start", &au->play_on_start);
          if (ImGui::Button("Preview SFX")) {
            auto h = engine::audio::AudioEngine::LoadSound(au->sound_path);
            engine::audio::AudioEngine::PlaySfx(h, au->volume);
          }
          ImGui::SameLine();
          if (ImGui::SmallButton("Remove AudioSource")) {
            registry.RemoveComponent<engine::ecs::AudioSourceComponent>(
                selected);
          }
        }
      }

      if (auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(
              selected)) {
        if (ImGui::CollapsingHeader("RigidBody2D (?)",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "Applies gravity & velocity in Play mode. Pair with a "
                "non-trigger BoxCollider2D to stop on floors/walls.");
          }
          ImGui::DragFloat2("Velocity", &rb->velocity.x, 1.0f);
          ImGui::DragFloat("Gravity Scale", &rb->gravity_scale, 0.05f, 0.0f,
                           10.0f);
          ImGui::Checkbox("Kinematic", &rb->is_kinematic);
          if (ImGui::SmallButton("Remove RigidBody2D")) {
            registry.RemoveComponent<engine::ecs::RigidBody2DComponent>(
                selected);
          }
        }
      }
      if (auto* bc =
              registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(
                  selected)) {
        if (ImGui::CollapsingHeader("BoxCollider2D (?)",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "Defines a 2D AABB hitbox (green outline). Solid unless 'Is "
                "Trigger' is checked; queryable in Lua via "
                "engine.is_colliding(a, b).");
          }
          ImGui::DragFloat2("Collider Size", &bc->size.x, 1.0f, 1.0f, 512.0f);
          ImGui::DragFloat2("Offset", &bc->offset.x, 1.0f);
          ImGui::Checkbox("Is Trigger", &bc->is_trigger);
          if (ImGui::SmallButton("Remove BoxCollider2D")) {
            registry.RemoveComponent<engine::ecs::BoxCollider2DComponent>(
                selected);
          }
        }
      }
      if (auto* hp = registry.TryGetComponent<engine::ecs::HealthComponent>(
              selected)) {
        if (ImGui::CollapsingHeader("Health",
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
          ImGui::DragFloat("HP", &hp->hp, 1.0f, 0.0f, hp->max_hp);
          ImGui::DragFloat("Max HP", &hp->max_hp, 1.0f, 1.0f, 10000.0f);
          if (ImGui::SmallButton("Remove Health")) {
            registry.RemoveComponent<engine::ecs::HealthComponent>(selected);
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
        if (!registry.HasComponent<engine::ecs::AudioSourceComponent>(
                selected) &&
            ImGui::MenuItem("AudioSource")) {
          registry.AddComponent<engine::ecs::AudioSourceComponent>(selected);
        }
        if (!registry.HasComponent<engine::ecs::RigidBody2DComponent>(
                selected) &&
            ImGui::MenuItem("RigidBody2D")) {
          registry.AddComponent<engine::ecs::RigidBody2DComponent>(selected);
        }
        if (!registry.HasComponent<engine::ecs::BoxCollider2DComponent>(
                selected) &&
            ImGui::MenuItem("BoxCollider2D")) {
          auto& bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
              selected);
          if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(
                  selected)) {
            bc.size = sp->size;
          }
        }
        if (!registry.HasComponent<engine::ecs::HealthComponent>(selected) &&
            ImGui::MenuItem("Health")) {
          registry.AddComponent<engine::ecs::HealthComponent>(selected);
        }
        ImGui::EndPopup();
      }
    } else {
      ImGui::TextDisabled("No entity selected.");
    }
    ImGui::End();

    // Asset Browser & Console
    ImGui::Begin("Assets & Console");
    if (ImGui::BeginTabBar("BottomTabs")) {
      if (ImGui::BeginTabItem("Console")) {
        if (ImGui::SmallButton("Clear")) {
          console_logs.clear();
        }
        ImGui::Separator();
        ImGui::BeginChild("ConsoleScroll");
        for (const auto& line : console_logs) {
          ImGui::TextUnformatted(line.c_str());
        }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
          ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Assets")) {
        ImGui::Text("Assets: hero_run.png, enemy_run.png, Quicksand-Regular.ttf");
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Sprite Editor")) {
        static std::vector<std::vector<std::uint32_t>> frames(
            2, std::vector<std::uint32_t>(16 * 16, 0x00000000));
        static int active_frame = 0;
        static ImVec4 brush_col(0.25f, 0.85f, 0.45f, 1.0f);

        ImGui::ColorEdit4("Brush", &brush_col.x,
                          ImGuiColorEditFlags_NoInputs);
        ImGui::SameLine();
        for (int f = 0; f < static_cast<int>(frames.size()); ++f) {
          if (f > 0) ImGui::SameLine();
          std::string label = "F" + std::to_string(f);
          if (ImGui::Selectable(label.c_str(), active_frame == f, 0,
                                ImVec2(28, 20))) {
            active_frame = f;
          }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("+Frame") && frames.size() < 8) {
          frames.emplace_back(16 * 16, 0x00000000);
          active_frame = static_cast<int>(frames.size()) - 1;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear")) {
          std::fill(frames[active_frame].begin(), frames[active_frame].end(),
                    0x00000000);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Sync from Selected") &&
            registry.IsAlive(selected)) {
          if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(
                  selected)) {
            brush_col = ImVec4(sp->color.r, sp->color.g, sp->color.b, sp->color.a);
            std::fill(frames[active_frame].begin(), frames[active_frame].end(),
                      ImGui::ColorConvertFloat4ToU32(brush_col));
          }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Apply to Selected") &&
            registry.IsAlive(selected)) {
          if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(
                  selected)) {
            const std::uint32_t n = static_cast<std::uint32_t>(frames.size());
            const std::uint32_t w = 16 * n;
            const std::uint32_t h = 16;
            std::vector<std::uint8_t> rgba(w * h * 4, 0);
            for (std::uint32_t f = 0; f < n; ++f) {
              for (std::uint32_t y = 0; y < 16; ++y) {
                for (std::uint32_t x = 0; x < 16; ++x) {
                  const std::uint32_t c = frames[f][(15 - y) * 16 + x];
                  const std::size_t idx = (y * w + (f * 16 + x)) * 4;
                  rgba[idx + 0] = static_cast<std::uint8_t>((c >> 0) & 0xFF);
                  rgba[idx + 1] = static_cast<std::uint8_t>((c >> 8) & 0xFF);
                  rgba[idx + 2] = static_cast<std::uint8_t>((c >> 16) & 0xFF);
                  rgba[idx + 3] = static_cast<std::uint8_t>((c >> 24) & 0xFF);
                }
              }
            }
            engine::renderer::TextureSpecification spec;
            spec.width = w;
            spec.height = h;
            spec.format = engine::renderer::TextureFormat::RGBA8;
            spec.generate_mips = false;
            sp->texture = engine::renderer::Texture2D::Create(spec);
            sp->texture->SetData(rgba.data(),
                                 static_cast<std::uint32_t>(rgba.size()));
            sp->animation.frame_count = static_cast<int>(n);
            sp->animation.Reset();
          }
        }

        // 16x16 Interactive Pixel Canvas
        const float cell = 10.0f;
        ImVec2 origin = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGui::InvisibleButton("##PixelCanvas", ImVec2(16 * cell, 16 * cell));
        const bool hovered = ImGui::IsItemHovered();
        for (int y = 0; y < 16; ++y) {
          for (int x = 0; x < 16; ++x) {
            ImVec2 p0(origin.x + x * cell, origin.y + y * cell);
            ImVec2 p1(p0.x + cell, p0.y + cell);
            const std::uint32_t c = frames[active_frame][y * 16 + x];
            if ((c >> 24) != 0) {
              dl->AddRectFilled(p0, p1, c);
            } else {
              dl->AddRectFilled(p0, p1,
                                ((x + y) % 2 == 0) ? IM_COL32(35, 38, 45, 255)
                                                   : IM_COL32(45, 48, 56, 255));
            }
            if (hovered && ImGui::IsMouseHoveringRect(p0, p1)) {
              if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                frames[active_frame][y * 16 + x] =
                    ImGui::ColorConvertFloat4ToU32(brush_col);
              } else if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
                frames[active_frame][y * 16 + x] = 0x00000000;
              }
            }
          }
        }
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    ImGui::End();

    if (is_playing) {
      const std::string gs = lua_vm.GetGlobalString("game_state", "playing");
      if (gs == "title") {
        ImGui::SetNextWindowPos(ImVec2(win_w * 0.5f - 160.0f, win_h * 0.5f - 80.0f));
        ImGui::SetNextWindowSize(ImVec2(320, 160));
        ImGui::Begin("Title Screen", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
        ImGui::Text("SHOWCASE PLATFORMER");
        ImGui::Text("A/D: Move | Space: Jump");
        if (ImGui::Button("START GAME", ImVec2(-1, 40))) {
          lua_vm.ExecuteString("game_state = 'playing'");
        }
        ImGui::End();
      } else if (gs == "win" || gs == "loss") {
        ImGui::SetNextWindowPos(ImVec2(win_w * 0.5f - 150.0f, win_h * 0.5f - 70.0f));
        ImGui::SetNextWindowSize(ImVec2(300, 140));
        ImGui::Begin(gs == "win" ? "VICTORY!" : "GAME OVER", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
        ImGui::Text(gs == "win" ? "You cleared all levels!" : "You hit an enemy!");
        if (ImGui::Button("Play Again", ImVec2(-1, 36))) {
          LoadSceneFromFile("demos/editor/level1.scene", registry, &selected);
          lua_vm.ExecuteString("game_state = 'playing'; current_level = 1");
        }
        ImGui::End();
      } else {
        const std::string next_lvl = lua_vm.GetGlobalString("load_next_level", "");
        if (!next_lvl.empty()) {
          LoadSceneFromFile(next_lvl, registry, &selected);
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
