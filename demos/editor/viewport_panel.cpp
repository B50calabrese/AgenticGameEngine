#include "viewport_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>

#include <imgui.h>

#include "asset_browser_model.h"
#include "viewport_math.h"

namespace editor {

namespace {

void DrawSprites(EditorState& state, float dt, bool animate_and_highlight) {
  state.registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
          engine::ecs::SpriteComponent& sp) {
        const float w = sp.size.x * tf.scale.x;
        const float h = sp.size.y * tf.scale.y;
        if (sp.texture && sp.texture->IsLoaded()) {
          if (animate_and_highlight && state.is_playing) {
            sp.animation.Update(dt);
          }
          engine::math::Vector2 uv0;
          engine::math::Vector2 uv1;
          sp.animation.GetFrameUVs(&uv0, &uv1);
          engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
              tf.position, {w, h}, sp.texture, uv0, uv1, tf.rotation_radians, sp.color);
        } else {
          engine::renderer::PrimitiveRenderer::DrawRotatedQuad(tf.position, {w, h},
                                                               tf.rotation_radians, sp.color);
        }
        if (animate_and_highlight && eid == state.selected) {
          engine::renderer::PrimitiveRenderer::DrawRectOutline(
              tf.position.x - 2.0f, tf.position.y - 2.0f, w + 4.0f, h + 4.0f,
              engine::renderer::Color::Yellow(), 2.0f);
        }
      });
}

void ResizeFramebufferIfNeeded(const std::shared_ptr<engine::renderer::Framebuffer>& fbo,
                               const engine::math::Vector2& target_size) {
  std::uint32_t w = 0;
  std::uint32_t h = 0;
  if (!ClampViewportSize(target_size.x, target_size.y, &w, &h)) {
    return;
  }
  const auto& spec = fbo->GetSpecification();
  if (w != spec.width || h != spec.height) {
    fbo->Resize(w, h);
  }
}

void HandleSceneDragDrop(EditorState& state, const ViewportRect& vp) {
  if (!ImGui::BeginDragDropTarget()) {
    return;
  }
  if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kAssetDragDropPayload)) {
    if (payload->Data && payload->DataSize > 0) {
      const std::string asset_path(static_cast<const char*>(payload->Data));
      const AssetKind kind = ClassifyAssetExtension(asset_path);
      const ImVec2 mouse = ImGui::GetMousePos();
      const engine::math::Vector2 world_pos =
          ScreenToSceneWorld(vp, mouse.x, mouse.y, state.cam_x, state.cam_y, state.cam_zoom);

      if (kind == AssetKind::kTexture) {
        auto eid = state.registry.CreateEntity();
        std::string label = std::filesystem::path(asset_path).stem().string();
        if (label.empty()) {
          label = "Sprite";
        }
        state.registry.AddComponent<engine::ecs::TagComponent>(eid, label);

        engine::math::Vector2 spawn_pos = world_pos;
        if (state.snap_to_grid && state.grid_size > 0.0f) {
          spawn_pos.x = std::round(spawn_pos.x / state.grid_size) * state.grid_size;
          spawn_pos.y = std::round(spawn_pos.y / state.grid_size) * state.grid_size;
        }
        state.registry.AddComponent<engine::ecs::Transform2DComponent>(eid, spawn_pos);

        auto& sp = state.registry.AddComponent<engine::ecs::SpriteComponent>(eid);
        sp.texture = engine::renderer::Texture2D::Create(asset_path);
        if (sp.texture && sp.texture->IsLoaded()) {
          sp.size.x = std::clamp(static_cast<float>(sp.texture->GetWidth()), 16.0f, 256.0f);
          sp.size.y = std::clamp(static_cast<float>(sp.texture->GetHeight()), 16.0f, 256.0f);
        } else {
          sp.size = {48.0f, 48.0f};
        }
        state.selected = eid;
      } else if (kind == AssetKind::kScene) {
        engine::serialization::SceneSerializer::Load(asset_path, state.registry, &state.selected);
      }
    }
  }
  ImGui::EndDragDropTarget();
}

void HandleSceneMouseInteraction(EditorState& state, const ViewportRect& vp, bool image_hovered) {
  ImGuiIO& io = ImGui::GetIO();
  if (image_hovered && io.MouseWheel != 0.0f) {
    state.cam_zoom = std::clamp(state.cam_zoom + io.MouseWheel * 0.1f, 0.25f, 4.0f);
  }
  if (image_hovered && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ||
                        ImGui::IsMouseDragging(ImGuiMouseButton_Right))) {
    state.cam_x -= io.MouseDelta.x / state.cam_zoom;
    state.cam_y += io.MouseDelta.y / state.cam_zoom;
  }

  const engine::math::Vector2 world_pos = ScreenToSceneWorld(
      vp, io.MousePos.x, io.MousePos.y, state.cam_x, state.cam_y, state.cam_zoom);

  if (image_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    state.selected = engine::ecs::kNullEntity;
    state.is_dragging_entity = false;
    state.registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
        [&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
            const engine::ecs::SpriteComponent& sp) {
          const float w = sp.size.x * tf.scale.x;
          const float h = sp.size.y * tf.scale.y;
          if (world_pos.x >= tf.position.x && world_pos.x <= tf.position.x + w &&
              world_pos.y >= tf.position.y && world_pos.y <= tf.position.y + h) {
            state.selected = eid;
            state.is_dragging_entity = true;
          }
        });
  }

  if (state.is_dragging_entity && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
      state.registry.IsAlive(state.selected)) {
    if (auto* tf =
            state.registry.TryGetComponent<engine::ecs::Transform2DComponent>(state.selected)) {
      if (state.snap_to_grid && state.grid_size > 0.0f) {
        tf->position.x = std::round((world_pos.x - 20.0f) / state.grid_size) * state.grid_size;
        tf->position.y = std::round((world_pos.y - 20.0f) / state.grid_size) * state.grid_size;
      } else {
        tf->position.x += io.MouseDelta.x / state.cam_zoom;
        tf->position.y -= io.MouseDelta.y / state.cam_zoom;
      }
    }
  } else {
    state.is_dragging_entity = false;
  }
}

}  // namespace

void RenderSceneToFramebuffer(EditorState& state, float dt) {
  if (!state.scene_fbo) {
    return;
  }
  ResizeFramebufferIfNeeded(state.scene_fbo, state.scene_viewport_size);
  if (!state.scene_fbo->IsComplete()) {
    return;
  }

  const auto& spec = state.scene_fbo->GetSpecification();
  const float fbo_w = static_cast<float>(spec.width);
  const float fbo_h = static_cast<float>(spec.height);
  const float safe_zoom = std::max(state.cam_zoom, 0.001f);

  state.scene_fbo->Bind();
  engine::renderer::RenderCommand::SetClearColor(
      engine::renderer::Color(0.08f, 0.09f, 0.12f, 1.0f));
  engine::renderer::RenderCommand::Clear();

  const auto view_proj =
      engine::math::Matrix4::Orthographic(state.cam_x, state.cam_x + fbo_w / safe_zoom, state.cam_y,
                                          state.cam_y + fbo_h / safe_zoom, -1.0f, 1.0f);
  engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);

  if (state.show_grid && state.grid_size >= 4.0f) {
    const float x0 = std::floor(state.cam_x / state.grid_size) * state.grid_size;
    const float x1 = state.cam_x + fbo_w / safe_zoom;
    const float y0 = std::floor(state.cam_y / state.grid_size) * state.grid_size;
    const float y1 = state.cam_y + fbo_h / safe_zoom;
    const engine::renderer::Color grid_col(0.18f, 0.20f, 0.26f, 0.6f);
    for (float gx = x0; gx <= x1; gx += state.grid_size) {
      engine::renderer::PrimitiveRenderer::DrawLine(gx, y0, gx, y1, grid_col, 1.0f);
    }
    for (float gy = y0; gy <= y1; gy += state.grid_size) {
      engine::renderer::PrimitiveRenderer::DrawLine(x0, gy, x1, gy, grid_col, 1.0f);
    }
  }

  DrawSprites(state, dt, true);

  state.registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>()
      .Each([&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
                const engine::ecs::BoxCollider2DComponent& bc) {
        engine::renderer::PrimitiveRenderer::DrawRectOutline(
            tf.position.x + bc.offset.x, tf.position.y + bc.offset.y, bc.size.x, bc.size.y,
            engine::renderer::Color(0.2f, 0.95f, 0.35f, 0.85f), 1.5f);
      });

  engine::renderer::PrimitiveRenderer::EndBatch();
  state.scene_fbo->Unbind();
}

void RenderGameToFramebuffer(EditorState& state, float dt) {
  if (!state.game_fbo) {
    return;
  }
  ResizeFramebufferIfNeeded(state.game_fbo, state.game_viewport_size);
  if (!state.game_fbo->IsComplete()) {
    return;
  }

  const auto& spec = state.game_fbo->GetSpecification();
  const float fbo_w = static_cast<float>(spec.width);
  const float fbo_h = static_cast<float>(spec.height);

  state.game_fbo->Bind();
  engine::renderer::RenderCommand::SetClearColor(
      engine::renderer::Color(0.05f, 0.06f, 0.09f, 1.0f));
  engine::renderer::RenderCommand::Clear();

  bool has_camera = false;
  engine::renderer::Camera2DComponent active_cam;
  state.registry.GetView<engine::renderer::Camera2DComponent>().Each(
      [&](engine::ecs::EntityId, const engine::renderer::Camera2DComponent& cam) {
        if (!has_camera) {
          active_cam = cam;
          has_camera = true;
        }
      });

  engine::math::Matrix4 view_proj;
  if (has_camera) {
    active_cam.viewport_width = fbo_w;
    active_cam.viewport_height = fbo_h;
    view_proj = engine::renderer::Camera2DSystem::GetViewProjection(active_cam);
  } else {
    view_proj = engine::math::Matrix4::Orthographic(-fbo_w * 0.5f, fbo_w * 0.5f, -fbo_h * 0.5f,
                                                    fbo_h * 0.5f, -1.0f, 1.0f);
  }

  engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
  DrawSprites(state, dt, false);
  engine::renderer::PrimitiveRenderer::EndBatch();
  state.game_fbo->Unbind();
}

void DrawSceneViewportPanel(EditorState& state) {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::Begin("Scene", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  state.scene_viewport_focused = ImGui::IsWindowFocused();
  state.scene_viewport_hovered = ImGui::IsWindowHovered();

  const ImVec2 avail = ImGui::GetContentRegionAvail();
  state.scene_viewport_size = {avail.x, avail.y};

  if (state.scene_fbo && state.scene_fbo->IsComplete() && avail.x >= 1.0f && avail.y >= 1.0f) {
    const ImTextureID tex_id =
        static_cast<ImTextureID>(state.scene_fbo->GetColorAttachmentRendererId());
    ImGui::Image(tex_id, avail, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

    const ImVec2 rect_min = ImGui::GetItemRectMin();
    const ImVec2 rect_size = ImGui::GetItemRectSize();
    const ViewportRect vp{rect_min.x, rect_min.y, rect_size.x, rect_size.y};
    const bool image_hovered = ImGui::IsItemHovered();

    HandleSceneDragDrop(state, vp);
    if (image_hovered || state.is_dragging_entity) {
      HandleSceneMouseInteraction(state, vp, image_hovered);
    }
  } else {
    ImGui::TextDisabled("Scene viewport unavailable.");
  }

  ImGui::End();
  ImGui::PopStyleVar();
}

void DrawGameViewportPanel(EditorState& state) {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::Begin("Game", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

  const ImVec2 avail = ImGui::GetContentRegionAvail();
  state.game_viewport_size = {avail.x, avail.y};

  if (state.game_fbo && state.game_fbo->IsComplete() && avail.x >= 1.0f && avail.y >= 1.0f) {
    const ImTextureID tex_id =
        static_cast<ImTextureID>(state.game_fbo->GetColorAttachmentRendererId());
    ImGui::Image(tex_id, avail, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
  } else {
    ImGui::TextDisabled("Game viewport unavailable.");
  }

  ImGui::End();
  ImGui::PopStyleVar();
}

}  // namespace editor
