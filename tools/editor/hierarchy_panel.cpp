#include "hierarchy_panel.h"

#include <imgui.h>

namespace editor {

void DrawHierarchyPanel(EditorState& state) {
  ImGui::Begin("Scene Hierarchy");
  if (ImGui::Button("+ Create Entity")) {
    auto e = state.registry.CreateEntity();
    state.registry.AddComponent<engine::ecs::TagComponent>(
        e, "Entity_" + std::to_string(engine::ecs::EntityIndex(e)));
    state.registry.AddComponent<engine::ecs::Transform2DComponent>(
        e, engine::math::Vector2(300.0f, 300.0f));
    state.registry.AddComponent<engine::ecs::SpriteComponent>(
        e, engine::math::Vector2(40.0f, 40.0f), engine::renderer::Color::Cyan());
    state.selected = e;
  }
  ImGui::SameLine();
  if (ImGui::Button("Duplicate") && state.registry.IsAlive(state.selected)) {
    auto dup = state.registry.CreateEntity();
    if (auto* t = state.registry.TryGetComponent<engine::ecs::TagComponent>(state.selected)) {
      state.registry.AddComponent<engine::ecs::TagComponent>(dup, t->tag + "_Copy");
    }
    if (auto* tf =
            state.registry.TryGetComponent<engine::ecs::Transform2DComponent>(state.selected)) {
      auto copy_tf = *tf;
      copy_tf.position.x += 32.0f;
      state.registry.AddComponent<engine::ecs::Transform2DComponent>(dup) = copy_tf;
    }
    if (auto* sp = state.registry.TryGetComponent<engine::ecs::SpriteComponent>(state.selected)) {
      state.registry.AddComponent<engine::ecs::SpriteComponent>(dup) = *sp;
    }
    if (auto* rb =
            state.registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(state.selected)) {
      state.registry.AddComponent<engine::ecs::RigidBody2DComponent>(dup) = *rb;
    }
    if (auto* bc =
            state.registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(state.selected)) {
      state.registry.AddComponent<engine::ecs::BoxCollider2DComponent>(dup) = *bc;
    }
    state.selected = dup;
  }
  ImGui::SameLine();
  if (ImGui::Button("Delete") && state.registry.IsAlive(state.selected)) {
    state.registry.QueueDestroy(state.selected);
    state.registry.FlushDestroyed();
    state.selected = engine::ecs::kNullEntity;
  }
  ImGui::Separator();
  state.registry.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        if (ImGui::Selectable(tag.tag.c_str(), eid == state.selected)) {
          state.selected = eid;
        }
      });
  ImGui::End();
}

}  // namespace editor
