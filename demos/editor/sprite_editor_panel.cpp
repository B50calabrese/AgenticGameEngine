#include "sprite_editor_panel.h"

#include <cstdint>
#include <vector>

#include <imgui.h>

namespace editor {

void DrawSpriteEditorPanel(EditorState& state) {
  ImGui::Begin("Assets & Console");
  if (ImGui::BeginTabBar("BottomTabs")) {
    if (ImGui::BeginTabItem("Console")) {
      if (ImGui::SmallButton("Clear")) {
        state.console_logs.clear();
      }
      ImGui::Separator();
      ImGui::BeginChild("ConsoleScroll");
      for (const auto& line : state.console_logs) {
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

      ImGui::ColorEdit4("Brush", &brush_col.x, ImGuiColorEditFlags_NoInputs);
      ImGui::SameLine();
      for (int f = 0; f < static_cast<int>(frames.size()); ++f) {
        if (f > 0)
          ImGui::SameLine();
        std::string label = "F" + std::to_string(f);
        if (ImGui::Selectable(label.c_str(), active_frame == f, 0, ImVec2(28, 20))) {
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
        std::fill(frames[active_frame].begin(), frames[active_frame].end(), 0x00000000);
      }
      ImGui::SameLine();
      if (ImGui::SmallButton("Sync from Selected") && state.registry.IsAlive(state.selected)) {
        if (auto* sp =
                state.registry.TryGetComponent<engine::ecs::SpriteComponent>(state.selected)) {
          brush_col = ImVec4(sp->color.r, sp->color.g, sp->color.b, sp->color.a);
          std::fill(frames[active_frame].begin(), frames[active_frame].end(),
                    ImGui::ColorConvertFloat4ToU32(brush_col));
        }
      }
      ImGui::SameLine();
      if (ImGui::SmallButton("Apply to Selected") && state.registry.IsAlive(state.selected)) {
        if (auto* sp =
                state.registry.TryGetComponent<engine::ecs::SpriteComponent>(state.selected)) {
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
          sp->texture->SetData(rgba.data(), static_cast<std::uint32_t>(rgba.size()));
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
            dl->AddRectFilled(
                p0, p1, ((x + y) % 2 == 0) ? IM_COL32(35, 38, 45, 255) : IM_COL32(45, 48, 56, 255));
          }
          if (hovered && ImGui::IsMouseHoveringRect(p0, p1)) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
              frames[active_frame][y * 16 + x] = ImGui::ColorConvertFloat4ToU32(brush_col);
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
}

}  // namespace editor
