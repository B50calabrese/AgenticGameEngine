#include "inspector_panel.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <imgui.h>

#include "asset_browser_model.h"

namespace editor {

void DrawInspectorPanel(EditorState& state) {
  ImGui::Begin("Inspector");
  if (state.registry.IsAlive(state.selected)) {
    if (auto* tag = state.registry.TryGetComponent<engine::ecs::TagComponent>(state.selected)) {
      char name_buf[128] = {};
      std::snprintf(name_buf, sizeof(name_buf), "%s", tag->tag.c_str());
      if (ImGui::InputText("Name", name_buf, sizeof(name_buf))) {
        tag->tag = name_buf;
      }
    }
    ImGui::Separator();
    if (auto* tf =
            state.registry.TryGetComponent<engine::ecs::Transform2DComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("Transform2D", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat2("Position", &tf->position.x, 1.0f);
        ImGui::DragFloat2("Scale", &tf->scale.x, 0.05f, 0.1f, 10.0f);
        ImGui::DragFloat("Rotation", &tf->rotation_radians, 0.02f);
        if (ImGui::SmallButton("Remove Transform2D")) {
          state.registry.RemoveComponent<engine::ecs::Transform2DComponent>(state.selected);
        }
      }
    }
    if (auto* sp = state.registry.TryGetComponent<engine::ecs::SpriteComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("Sprite", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat2("Size", &sp->size.x, 1.0f, 1.0f, 512.0f);
        ImGui::ColorEdit4("Color", &sp->color.r);
        static char tex_buf[256] = "demos/sprite_anim_demo/hero_run.png";
        static engine::ecs::EntityId last_tex_entity = engine::ecs::kNullEntity;
        if (last_tex_entity != state.selected) {
          last_tex_entity = state.selected;
          if (sp->texture && !sp->texture->GetPath().empty()) {
            std::snprintf(tex_buf, sizeof(tex_buf), "%s", sp->texture->GetPath().c_str());
          }
        }
        ImGui::SetNextItemWidth(-55.0f);
        ImGui::InputText("##Texture", tex_buf, sizeof(tex_buf));
        if (ImGui::BeginDragDropTarget()) {
          if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kAssetDragDropPayload)) {
            if (payload->Data && payload->DataSize > 0) {
              const std::string dropped(static_cast<const char*>(payload->Data));
              if (ClassifyAssetExtension(dropped) == AssetKind::kTexture) {
                std::snprintf(tex_buf, sizeof(tex_buf), "%s", dropped.c_str());
                sp->texture = engine::renderer::Texture2D::Create(dropped);
              }
            }
          }
          ImGui::EndDragDropTarget();
        }
        ImGui::SameLine();
        if (ImGui::Button("Load")) {
          sp->texture = engine::renderer::Texture2D::Create(tex_buf);
        }
        ImGui::DragInt("Anim Frames", &sp->animation.frame_count, 1, 1, 16);
        ImGui::DragFloat("Anim FPS", &sp->animation.fps, 0.5f, 1.0f, 60.0f);
        if (ImGui::SmallButton("Remove Sprite")) {
          state.registry.RemoveComponent<engine::ecs::SpriteComponent>(state.selected);
        }
      }
    }
    if (auto* sc = state.registry.TryGetComponent<engine::ecs::ScriptComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("Script (Lua)", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (sc->script_path.empty()) {
          sc->script_path =
              (std::filesystem::temp_directory_path() / "age_editor_script.lua").string();
        }
        char script_buf[256] = {};
        std::snprintf(script_buf, sizeof(script_buf), "%s", sc->script_path.c_str());
        if (ImGui::InputText("Script Path", script_buf, sizeof(script_buf))) {
          sc->script_path = script_buf;
          sc->initialized = false;
        }
        if (ImGui::BeginDragDropTarget()) {
          if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kAssetDragDropPayload)) {
            if (payload->Data && payload->DataSize > 0) {
              const std::string dropped(static_cast<const char*>(payload->Data));
              if (ClassifyAssetExtension(dropped) == AssetKind::kScript) {
                sc->script_path = dropped;
                sc->initialized = false;
              }
            }
          }
          ImGui::EndDragDropTarget();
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
            std::snprintf(code_buf, sizeof(code_buf), "%s", ss.str().c_str());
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
        const char* template_names[] = {"Select Template...", "Mover (Circle)", "Log (Hello)",
                                        "Player (WASD)"};
        if (ImGui::BeginCombo("Template", template_names[selected_template])) {
          if (ImGui::Selectable("Mover (Circle)", selected_template == 1)) {
            selected_template = 1;
            std::snprintf(code_buf, sizeof(code_buf), "%s",
                          "t = 0\nfunction on_create()\n  engine.log('Mover ready!')\n"
                          "end\nfunction on_update()\n  t = t + dt\n"
                          "  engine.draw_circle(480 + math.sin(t * 2) * 120, 270, 20, "
                          "1, 0.8, 0.2, 1)\nend\n");
          }
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Animates a yellow circle back and forth using sin(t).");
          }
          if (ImGui::Selectable("Log (Hello)", selected_template == 2)) {
            selected_template = 2;
            std::snprintf(code_buf, sizeof(code_buf), "%s",
                          "function on_create()\n  engine.log('Entity created!')\nend\n"
                          "function on_update()\nend\n");
          }
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Logs a message to the Console when Play mode starts.");
          }
          if (ImGui::Selectable("Player (WASD)", selected_template == 3)) {
            selected_template = 3;
            std::snprintf(code_buf, sizeof(code_buf), "%s",
                          "function on_create()\n  engine.log('Player WASD ready!')\n"
                          "end\nfunction on_update()\n  local spd = 200 * dt\n"
                          "  if engine.is_key_pressed(engine.KEY_W) then engine.move(entity_id, "
                          "0, spd) end\n"
                          "  if engine.is_key_pressed(engine.KEY_S) then engine.move(entity_id, "
                          "0, -spd) end\n"
                          "  if engine.is_key_pressed(engine.KEY_A) then engine.move(entity_id, "
                          "-spd, 0) end\n"
                          "  if engine.is_key_pressed(engine.KEY_D) then engine.move(entity_id, "
                          "spd, 0) end\n"
                          "end\n");
          }
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Moves this entity with WASD keys during Play mode.");
          }
          ImGui::EndCombo();
        }
        ImGui::InputTextMultiline("##LuaSource", code_buf, sizeof(code_buf),
                                  ImVec2(-FLT_MIN, 160.0f));
        ImGui::TextColored(
            validation_ok ? ImVec4(0.3f, 0.9f, 0.4f, 1.0f) : ImVec4(0.95f, 0.3f, 0.3f, 1.0f), "%s",
            validation_msg.c_str());

        if (ImGui::SmallButton("Remove Script")) {
          state.registry.RemoveComponent<engine::ecs::ScriptComponent>(state.selected);
        }
      }
    }

    if (auto* au =
            state.registry.TryGetComponent<engine::ecs::AudioSourceComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("AudioSource", ImGuiTreeNodeFlags_DefaultOpen)) {
        char audio_buf[256] = {};
        std::snprintf(audio_buf, sizeof(audio_buf), "%s", au->sound_path.c_str());
        if (ImGui::InputText("Sound Path", audio_buf, sizeof(audio_buf))) {
          au->sound_path = audio_buf;
        }
        if (ImGui::BeginDragDropTarget()) {
          if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kAssetDragDropPayload)) {
            if (payload->Data && payload->DataSize > 0) {
              const std::string dropped(static_cast<const char*>(payload->Data));
              if (ClassifyAssetExtension(dropped) == AssetKind::kAudio) {
                au->sound_path = dropped;
              }
            }
          }
          ImGui::EndDragDropTarget();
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
          state.registry.RemoveComponent<engine::ecs::AudioSourceComponent>(state.selected);
        }
      }
    }

    if (auto* rb =
            state.registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("RigidBody2D (?)", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::IsItemHovered()) {
          ImGui::SetTooltip(
              "Applies gravity & velocity in Play mode. Pair with a "
              "non-trigger BoxCollider2D to stop on floors/walls.");
        }
        ImGui::DragFloat2("Velocity", &rb->velocity.x, 1.0f);
        ImGui::DragFloat("Gravity Scale", &rb->gravity_scale, 0.05f, 0.0f, 10.0f);
        ImGui::Checkbox("Kinematic", &rb->is_kinematic);
        if (ImGui::SmallButton("Remove RigidBody2D")) {
          state.registry.RemoveComponent<engine::ecs::RigidBody2DComponent>(state.selected);
        }
      }
    }
    if (auto* bc =
            state.registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("BoxCollider2D (?)", ImGuiTreeNodeFlags_DefaultOpen)) {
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
          state.registry.RemoveComponent<engine::ecs::BoxCollider2DComponent>(state.selected);
        }
      }
    }
    if (auto* hp = state.registry.TryGetComponent<engine::ecs::HealthComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("Health", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat("HP", &hp->hp, 1.0f, 0.0f, hp->max_hp);
        ImGui::DragFloat("Max HP", &hp->max_hp, 1.0f, 1.0f, 10000.0f);
        if (ImGui::SmallButton("Remove Health")) {
          state.registry.RemoveComponent<engine::ecs::HealthComponent>(state.selected);
        }
      }
    }
    if (auto* cam =
            state.registry.TryGetComponent<engine::renderer::Camera2DComponent>(state.selected)) {
      if (ImGui::CollapsingHeader("Camera2D", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat2("Camera Pos", &cam->position.x, 1.0f);
        ImGui::DragFloat("Zoom", &cam->zoom, 0.05f, 0.1f, 8.0f);
        ImGui::DragFloat("Follow Smoothing", &cam->follow_smoothing, 0.25f, 0.0f, 30.0f);
        ImGui::Checkbox("Clamp to Bounds", &cam->clamp_to_bounds);
        if (cam->clamp_to_bounds) {
          ImGui::DragFloat2("Bounds Min", &cam->bounds_min.x, 4.0f);
          ImGui::DragFloat2("Bounds Max", &cam->bounds_max.x, 4.0f);
        }
        if (ImGui::SmallButton("Remove Camera2D")) {
          state.registry.RemoveComponent<engine::renderer::Camera2DComponent>(state.selected);
        }
      }
    }

    ImGui::Separator();
    if (ImGui::Button("+ Add Component")) {
      ImGui::OpenPopup("AddComponentPopup");
    }
    if (ImGui::BeginPopup("AddComponentPopup")) {
      if (!state.registry.HasComponent<engine::ecs::Transform2DComponent>(state.selected) &&
          ImGui::MenuItem("Transform2D")) {
        state.registry.AddComponent<engine::ecs::Transform2DComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::ecs::SpriteComponent>(state.selected) &&
          ImGui::MenuItem("Sprite")) {
        state.registry.AddComponent<engine::ecs::SpriteComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::ecs::ScriptComponent>(state.selected) &&
          ImGui::MenuItem("Script (Lua)")) {
        state.registry.AddComponent<engine::ecs::ScriptComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::ecs::AudioSourceComponent>(state.selected) &&
          ImGui::MenuItem("AudioSource")) {
        state.registry.AddComponent<engine::ecs::AudioSourceComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::ecs::RigidBody2DComponent>(state.selected) &&
          ImGui::MenuItem("RigidBody2D")) {
        state.registry.AddComponent<engine::ecs::RigidBody2DComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::ecs::BoxCollider2DComponent>(state.selected) &&
          ImGui::MenuItem("BoxCollider2D")) {
        auto& bc = state.registry.AddComponent<engine::ecs::BoxCollider2DComponent>(state.selected);
        if (auto* sp =
                state.registry.TryGetComponent<engine::ecs::SpriteComponent>(state.selected)) {
          bc.size = sp->size;
        }
      }
      if (!state.registry.HasComponent<engine::ecs::HealthComponent>(state.selected) &&
          ImGui::MenuItem("Health")) {
        state.registry.AddComponent<engine::ecs::HealthComponent>(state.selected);
      }
      if (!state.registry.HasComponent<engine::renderer::Camera2DComponent>(state.selected) &&
          ImGui::MenuItem("Camera2D")) {
        state.registry.AddComponent<engine::renderer::Camera2DComponent>(state.selected);
      }
      ImGui::EndPopup();
    }
  } else {
    ImGui::TextDisabled("No entity selected.");
  }
  ImGui::End();
}

}  // namespace editor
