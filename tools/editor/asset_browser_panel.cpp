#include "asset_browser_panel.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <imgui.h>

#include "asset_browser_model.h"

namespace editor {

namespace {

const char* KindBadge(AssetKind kind) {
  switch (kind) {
    case AssetKind::kDirectory:
      return "[DIR]";
    case AssetKind::kTexture:
      return "[IMG]";
    case AssetKind::kScript:
      return "[LUA]";
    case AssetKind::kScene:
      return "[SCN]";
    case AssetKind::kAudio:
      return "[SFX]";
    case AssetKind::kFont:
      return "[FNT]";
    case AssetKind::kOther:
    default:
      return "[FILE]";
  }
}

ImVec4 KindColor(AssetKind kind) {
  switch (kind) {
    case AssetKind::kDirectory:
      return ImVec4(0.95f, 0.80f, 0.35f, 1.0f);
    case AssetKind::kTexture:
      return ImVec4(0.45f, 0.85f, 0.95f, 1.0f);
    case AssetKind::kScript:
      return ImVec4(0.55f, 0.90f, 0.55f, 1.0f);
    case AssetKind::kScene:
      return ImVec4(0.85f, 0.60f, 0.95f, 1.0f);
    case AssetKind::kAudio:
      return ImVec4(0.95f, 0.60f, 0.45f, 1.0f);
    case AssetKind::kFont:
      return ImVec4(0.75f, 0.80f, 0.90f, 1.0f);
    case AssetKind::kOther:
    default:
      return ImVec4(0.70f, 0.72f, 0.76f, 1.0f);
  }
}

}  // namespace

void DrawAssetBrowserPanel(EditorState& state) {
  ImGui::Begin("Asset Browser");

  if (state.asset_root.empty()) {
    state.asset_root = std::filesystem::is_directory("demos") ? std::filesystem::path("demos")
                                                              : std::filesystem::current_path();
  }
  if (state.asset_current_dir.empty()) {
    state.asset_current_dir = state.asset_root;
  }

  static std::filesystem::path cached_dir;
  static std::string cached_filter;
  static std::vector<AssetEntry> cached_entries;
  static char filter_buf[128] = "";
  bool needs_rescan = (cached_dir != state.asset_current_dir) || (cached_filter != filter_buf);

  const bool at_root =
      (state.asset_current_dir.lexically_normal() == state.asset_root.lexically_normal());
  ImGui::BeginDisabled(at_root);
  if (ImGui::Button("Up")) {
    state.asset_current_dir = ResolveParentDirectory(state.asset_root, state.asset_current_dir);
    needs_rescan = true;
  }
  ImGui::EndDisabled();

  ImGui::SameLine();
  if (ImGui::Button("Refresh")) {
    needs_rescan = true;
  }

  ImGui::SameLine();
  ImGui::SetNextItemWidth(180.0f);
  if (ImGui::InputTextWithHint("##AssetFilter", "Filter...", filter_buf, sizeof(filter_buf))) {
    needs_rescan = true;
  }

  ImGui::SameLine();
  const std::filesystem::path rel = state.asset_current_dir.lexically_normal().lexically_relative(
      state.asset_root.lexically_normal());
  const std::string display_path =
      (rel.empty() || rel.generic_string() == ".")
          ? state.asset_root.generic_string()
          : (state.asset_root.generic_string() + "/" + rel.generic_string());
  ImGui::TextDisabled("%s", display_path.c_str());

  if (needs_rescan) {
    cached_dir = state.asset_current_dir;
    cached_filter = filter_buf;
    cached_entries = ScanAssetDirectory(state.asset_current_dir, cached_filter);
  }

  ImGui::Separator();
  ImGui::BeginChild("AssetGrid");

  const float cell_width = 160.0f;
  const float avail_w = ImGui::GetContentRegionAvail().x;
  const int columns = std::max(1, static_cast<int>(avail_w / cell_width));

  if (ImGui::BeginTable("AssetGridTable", columns, ImGuiTableFlags_SizingStretchSame)) {
    for (std::size_t i = 0; i < cached_entries.size(); ++i) {
      const AssetEntry& entry = cached_entries[i];
      ImGui::TableNextColumn();
      ImGui::PushID(static_cast<int>(i));

      ImGui::TextColored(KindColor(entry.kind), "%s", KindBadge(entry.kind));
      ImGui::SameLine();
      ImGui::Selectable(entry.name.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick);

      if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", entry.path.c_str());
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
          if (entry.kind == AssetKind::kDirectory) {
            state.asset_current_dir = entry.path;
          } else if (entry.kind == AssetKind::kScene) {
            engine::serialization::SceneSerializer::Load(entry.path, state.registry,
                                                         &state.selected);
          }
        }
      }

      if (entry.kind != AssetKind::kDirectory &&
          ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
        ImGui::SetDragDropPayload(kAssetDragDropPayload, entry.path.c_str(), entry.path.size() + 1);
        ImGui::Text("%s %s", KindBadge(entry.kind), entry.name.c_str());
        ImGui::EndDragDropSource();
      }

      ImGui::PopID();
    }
    ImGui::EndTable();
  }

  if (cached_entries.empty()) {
    ImGui::TextDisabled("No matching assets in this folder.");
  }

  ImGui::EndChild();
  ImGui::End();
}

}  // namespace editor
