#include "engine/renderer/sprites/visual_catalog.h"

#include "engine/assets/asset_manager.h"
#include "engine/internal/mini_json.h"
#include "engine/renderer/hal/render_command.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace engine::renderer::sprites {

namespace {

using engine::internal::JsonValue;

bool SetErr(std::string* out_error, const std::string& msg) {
  if (out_error != nullptr) {
    *out_error = msg;
  }
  return false;
}

bool ReadVec2(const JsonValue* val, const char* name, engine::math::Vector2* out_v,
              std::string* out_error) {
  if (val == nullptr || !val->IsArray() || val->array_val.size() != 2 ||
      !val->array_val[0].IsNumber() || !val->array_val[1].IsNumber()) {
    return SetErr(out_error, std::string("Missing or invalid vec2 for '") + name + "'");
  }
  out_v->x = static_cast<float>(val->array_val[0].number_val);
  out_v->y = static_cast<float>(val->array_val[1].number_val);
  return true;
}

bool ReadColor4(const JsonValue* val, engine::renderer::draw2d::Color* out_col,
                std::string* out_error) {
  if (val == nullptr || !val->IsArray() || val->array_val.size() != 4) {
    return SetErr(out_error, "'tint' must be a 4-element RGBA float array");
  }
  for (std::size_t i = 0; i < 4; ++i) {
    if (!val->array_val[i].IsNumber()) {
      return SetErr(out_error, "'tint' elements must be numeric");
    }
  }
  out_col->r = static_cast<float>(val->array_val[0].number_val);
  out_col->g = static_cast<float>(val->array_val[1].number_val);
  out_col->b = static_cast<float>(val->array_val[2].number_val);
  out_col->a = static_cast<float>(val->array_val[3].number_val);
  return true;
}

const std::string& EmptyString() {
  static const std::string kEmpty;
  return kEmpty;
}

}  // namespace

bool VisualCatalog::LoadAtlasFile(const std::string& path, std::string* out_error) {
  const std::string resolved = engine::assets::AssetManager::ResolvePath(path);
  std::ifstream in(resolved);
  if (!in.is_open()) {
    return SetErr(out_error, "Failed to open atlas manifest: " + resolved);
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  const std::string base_dir = std::filesystem::path(resolved).parent_path().string();
  if (!LoadAtlasJson(ss.str(), base_dir, out_error)) {
    return false;
  }

  if (engine::renderer::hal::RenderCommand::IsInitialized()) {
    for (std::size_t i = 0; i < textures_.size(); ++i) {
      if (textures_[i] == nullptr && i < texture_paths_.size() && !texture_paths_[i].empty()) {
        std::string tex_path = engine::assets::AssetManager::ResolvePath(texture_paths_[i]);
        if (!std::filesystem::exists(tex_path) && !base_dir.empty()) {
          const auto rel_to_atlas = std::filesystem::path(base_dir) / texture_paths_[i];
          if (std::filesystem::exists(rel_to_atlas)) {
            tex_path = rel_to_atlas.string();
          }
        }
        engine::renderer::hal::TextureSpecification spec;
        spec.filter = engine::renderer::hal::TextureFilter::kNearest;
        spec.wrap = engine::renderer::hal::TextureWrap::kClampToEdge;
        spec.generate_mips = false;
        textures_[i] = engine::assets::AssetManager::GetTexture(tex_path, spec);
      }
    }
  }
  return true;
}

bool VisualCatalog::LoadAtlasJson(const std::string& json_text, const std::string& base_dir,
                                  std::string* out_error) {
  JsonValue root;
  if (!engine::internal::ParseJson(json_text, &root, out_error)) {
    return false;
  }
  if (!root.IsObject()) {
    return SetErr(out_error, "Atlas manifest root must be an object");
  }

  const JsonValue* tex_path_val = root.Find("texture_path");
  if (tex_path_val == nullptr || !tex_path_val->IsString() || tex_path_val->string_val.empty()) {
    return SetErr(out_error, "Atlas manifest missing non-empty 'texture_path'");
  }
  std::string tex_path = tex_path_val->string_val;
  if (!base_dir.empty() && !std::filesystem::path(tex_path).is_absolute() &&
      !std::filesystem::exists(tex_path)) {
    const auto candidate = std::filesystem::path(base_dir) / tex_path;
    if (std::filesystem::exists(candidate)) {
      tex_path = candidate.lexically_normal().string();
    }
  }

  const JsonValue* tw_val = root.Find("texture_width");
  const JsonValue* th_val = root.Find("texture_height");
  if (tw_val == nullptr || !tw_val->IsNumber() || tw_val->number_val <= 0.0 || th_val == nullptr ||
      !th_val->IsNumber() || th_val->number_val <= 0.0) {
    return SetErr(out_error,
                  "Atlas manifest requires positive 'texture_width' and 'texture_height'");
  }

  const JsonValue* regions_val = root.Find("regions");
  if (regions_val == nullptr || !regions_val->IsObject() || regions_val->object_val.empty()) {
    return SetErr(out_error, "Atlas manifest requires non-empty 'regions' object");
  }

  const std::uint32_t tex_id = RegisterTexture(tex_path, nullptr);

  std::vector<AtlasRegion> parsed_regions;
  parsed_regions.reserve(regions_val->object_val.size());

  for (const auto& kv : regions_val->object_val) {
    if (kv.first.empty() || !kv.second.IsObject()) {
      return SetErr(out_error, "Invalid region entry in atlas manifest");
    }
    if (region_name_to_id_.find(kv.first) != region_name_to_id_.end()) {
      return SetErr(out_error, "Duplicate atlas region name: " + kv.first);
    }

    AtlasRegion reg;
    reg.name = kv.first;
    reg.texture_id = tex_id;

    const JsonValue* px_val = kv.second.Find("px");
    if (px_val == nullptr || !px_val->IsArray() || px_val->array_val.size() != 4 ||
        !px_val->array_val[2].IsNumber() || !px_val->array_val[3].IsNumber()) {
      return SetErr(out_error, "Atlas region '" + kv.first + "' invalid 'px' rectangle");
    }
    reg.size_px = {static_cast<float>(px_val->array_val[2].number_val),
                   static_cast<float>(px_val->array_val[3].number_val)};
    if (reg.size_px.x <= 0.0f || reg.size_px.y <= 0.0f) {
      return SetErr(out_error, "Atlas region '" + kv.first + "' must have positive pixel size");
    }

    if (!ReadVec2(kv.second.Find("uv_min"), "uv_min", &reg.uv_min, out_error) ||
        !ReadVec2(kv.second.Find("uv_max"), "uv_max", &reg.uv_max, out_error) ||
        !ReadVec2(kv.second.Find("pivot"), "pivot", &reg.pivot_norm, out_error)) {
      return false;
    }

    if (const JsonValue* sheet_val = kv.second.Find("is_sheet")) {
      if (!sheet_val->IsBool()) {
        return SetErr(out_error, "Atlas region '" + kv.first + "' 'is_sheet' must be boolean");
      }
      reg.is_sheet = sheet_val->bool_val;
    }

    if (reg.is_sheet) {
      const JsonValue* cols_val = kv.second.Find("cols");
      const JsonValue* rows_val = kv.second.Find("rows");
      if (cols_val == nullptr || !cols_val->IsNumber() || cols_val->number_val <= 0.0 ||
          rows_val == nullptr || !rows_val->IsNumber() || rows_val->number_val <= 0.0) {
        return SetErr(out_error,
                      "Sheet region '" + kv.first + "' requires positive 'cols' and 'rows'");
      }
      reg.cols = static_cast<std::uint16_t>(cols_val->number_val);
      reg.rows = static_cast<std::uint16_t>(rows_val->number_val);
      if (!ReadVec2(kv.second.Find("cell_size_px"), "cell_size_px", &reg.cell_size_px, out_error) ||
          reg.cell_size_px.x <= 0.0f || reg.cell_size_px.y <= 0.0f) {
        return SetErr(out_error,
                      "Sheet region '" + kv.first + "' requires positive 'cell_size_px'");
      }
    } else {
      reg.cell_size_px = reg.size_px;
    }

    parsed_regions.push_back(std::move(reg));
  }

  for (auto& reg : parsed_regions) {
    const std::uint32_t new_id = static_cast<std::uint32_t>(regions_.size() + 1u);
    reg.id = new_id;
    region_name_to_id_[reg.name] = new_id;
    regions_.push_back(std::move(reg));
  }
  return true;
}

bool VisualCatalog::LoadCatalogFile(const std::string& path, std::string* out_error,
                                    const RigRegistry* rigs) {
  const std::string resolved = engine::assets::AssetManager::ResolvePath(path);
  std::ifstream in(resolved);
  if (!in.is_open()) {
    return SetErr(out_error, "Failed to open visual catalog: " + resolved);
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return LoadCatalogJson(ss.str(), out_error, rigs);
}

bool VisualCatalog::LoadCatalogJson(const std::string& json_text, std::string* out_error,
                                    const RigRegistry* rigs) {
  JsonValue root;
  if (!engine::internal::ParseJson(json_text, &root, out_error)) {
    return false;
  }
  if (!root.IsObject()) {
    return SetErr(out_error, "Visual catalog root must be an object");
  }

  const JsonValue* visuals_val = root.Find("visuals");
  if (visuals_val == nullptr || !visuals_val->IsArray()) {
    return SetErr(out_error, "Visual catalog missing 'visuals' array");
  }

  std::vector<VisualEntry> parsed_visuals;
  parsed_visuals.reserve(visuals_val->array_val.size());

  for (const auto& item : visuals_val->array_val) {
    if (!item.IsObject()) {
      return SetErr(out_error, "Visual entry must be an object");
    }

    VisualEntry entry;
    const JsonValue* vid_val = item.Find("visual_id");
    if (vid_val == nullptr || !vid_val->IsString() || vid_val->string_val.empty()) {
      return SetErr(out_error, "Visual entry missing non-empty 'visual_id'");
    }
    if (visual_name_to_id_.find(vid_val->string_val) != visual_name_to_id_.end()) {
      return SetErr(out_error, "Duplicate visual_id: " + vid_val->string_val);
    }
    for (const auto& pending : parsed_visuals) {
      if (pending.name == vid_val->string_val) {
        return SetErr(out_error, "Duplicate visual_id in catalog: " + vid_val->string_val);
      }
    }
    entry.name = vid_val->string_val;

    const JsonValue* rig_val = item.Find("rig_id");
    if (rig_val == nullptr || !rig_val->IsString() || rig_val->string_val.empty()) {
      return SetErr(out_error, "Visual '" + entry.name + "' missing non-empty 'rig_id'");
    }
    entry.rig_name = rig_val->string_val;

    const JsonValue* mode_val = item.Find("mode");
    if (mode_val == nullptr || !mode_val->IsString()) {
      return SetErr(out_error, "Visual '" + entry.name + "' missing string 'mode'");
    }
    if (mode_val->string_val == "synced_sheet") {
      entry.mode = SlotBindingMode::kSyncedSheet;
    } else if (mode_val->string_val == "socket_sprite") {
      entry.mode = SlotBindingMode::kSocketSprite;
    } else {
      return SetErr(out_error, "Visual '" + entry.name + "' invalid mode: " + mode_val->string_val);
    }

    const JsonValue* layer_val = item.Find("layer");
    if (layer_val == nullptr || !layer_val->IsString() || layer_val->string_val.empty()) {
      return SetErr(out_error, "Visual '" + entry.name + "' missing non-empty 'layer'");
    }
    entry.layer_name = layer_val->string_val;

    if (const JsonValue* sock_val = item.Find("socket")) {
      if (!sock_val->IsNull()) {
        if (!sock_val->IsString()) {
          return SetErr(out_error, "Visual '" + entry.name + "' 'socket' must be string or null");
        }
        entry.socket_name = sock_val->string_val;
      }
    }
    if (entry.mode == SlotBindingMode::kSocketSprite && entry.socket_name.empty()) {
      return SetErr(out_error, "Socket sprite visual '" + entry.name + "' missing 'socket'");
    }

    const JsonValue* reg_val = item.Find("region_id");
    if (reg_val == nullptr || !reg_val->IsString() || reg_val->string_val.empty()) {
      return SetErr(out_error, "Visual '" + entry.name + "' missing non-empty 'region_id'");
    }
    entry.region_name = reg_val->string_val;
    const AtlasRegion* region = FindRegionByName(entry.region_name);
    if (region == nullptr) {
      return SetErr(out_error, "Visual '" + entry.name + "' references unknown region '" +
                                   entry.region_name + "'");
    }
    entry.region_id = region->id;
    entry.texture_id = region->texture_id;

    if (rigs != nullptr) {
      const SocketRig* rig = rigs->FindRigByName(entry.rig_name);
      if (rig == nullptr) {
        return SetErr(out_error, "Visual '" + entry.name + "' references missing rig_id '" +
                                     entry.rig_name + "'");
      }
      entry.rig_id = rig->id;
      entry.layer_index = rig->TryFindLayerIndex(entry.layer_name);
      if (entry.layer_index == kInvalidLayerIndex) {
        return SetErr(out_error, "Visual '" + entry.name + "' references unknown layer '" +
                                     entry.layer_name + "' on rig '" + entry.rig_name + "'");
      }
      if (entry.mode == SlotBindingMode::kSocketSprite) {
        entry.socket_id = rig->TryFindSocketId(entry.socket_name);
        if (entry.socket_id == kInvalidSocketId) {
          return SetErr(out_error, "Visual '" + entry.name + "' references unknown socket '" +
                                       entry.socket_name + "' on rig '" + entry.rig_name + "'");
        }
      }
    }

    if (const JsonValue* pal_val = item.Find("palette_id")) {
      if (!pal_val->IsNumber() || pal_val->number_val < 0.0) {
        return SetErr(out_error, "Visual '" + entry.name + "' 'palette_id' must be >= 0");
      }
      entry.default_palette_id = static_cast<std::uint16_t>(pal_val->number_val);
    }
    if (const JsonValue* zb_val = item.Find("z_bias")) {
      if (!zb_val->IsNumber()) {
        return SetErr(out_error, "Visual '" + entry.name + "' 'z_bias' must be numeric");
      }
      const int zb = static_cast<int>(zb_val->number_val);
      entry.default_z_bias = static_cast<std::int8_t>(
          std::clamp(zb, static_cast<int>(kMinZBias), static_cast<int>(kMaxZBias)));
    }
    if (const JsonValue* tint_val = item.Find("tint")) {
      if (!ReadColor4(tint_val, &entry.default_tint, out_error)) {
        return false;
      }
    }

    parsed_visuals.push_back(std::move(entry));
  }

  for (auto& entry : parsed_visuals) {
    const std::uint32_t new_id = static_cast<std::uint32_t>(visuals_.size() + 1u);
    entry.id = new_id;
    visual_name_to_id_[entry.name] = new_id;
    visuals_.push_back(std::move(entry));
  }
  return true;
}

std::uint32_t VisualCatalog::RegisterTexture(
    const std::string& texture_path, std::shared_ptr<engine::renderer::hal::Texture2D> tex) {
  auto it = path_to_texture_id_.find(texture_path);
  if (it != path_to_texture_id_.end()) {
    const std::uint32_t id = it->second;
    if (tex != nullptr && id > 0 && static_cast<std::size_t>(id - 1u) < textures_.size()) {
      textures_[static_cast<std::size_t>(id - 1u)] = std::move(tex);
    }
    return id;
  }
  const std::uint32_t id = static_cast<std::uint32_t>(textures_.size() + 1u);
  textures_.push_back(std::move(tex));
  texture_paths_.push_back(texture_path);
  path_to_texture_id_[texture_path] = id;
  return id;
}

void VisualCatalog::SetTexture(std::uint32_t texture_id,
                               std::shared_ptr<engine::renderer::hal::Texture2D> tex) {
  if (texture_id == 0 || static_cast<std::size_t>(texture_id) > textures_.size()) {
    return;
  }
  textures_[static_cast<std::size_t>(texture_id - 1u)] = std::move(tex);
}

const VisualEntry* VisualCatalog::GetVisual(std::uint32_t visual_id) const {
  if (visual_id == kInvalidVisualId || static_cast<std::size_t>(visual_id) > visuals_.size()) {
    return nullptr;
  }
  return &visuals_[static_cast<std::size_t>(visual_id - 1u)];
}

const VisualEntry* VisualCatalog::FindVisualByName(const std::string& visual_name) const {
  auto it = visual_name_to_id_.find(visual_name);
  if (it == visual_name_to_id_.end()) {
    return nullptr;
  }
  return GetVisual(it->second);
}

const AtlasRegion* VisualCatalog::GetRegion(std::uint32_t region_id) const {
  if (region_id == kInvalidAtlasRegionId || static_cast<std::size_t>(region_id) > regions_.size()) {
    return nullptr;
  }
  return &regions_[static_cast<std::size_t>(region_id - 1u)];
}

const AtlasRegion* VisualCatalog::FindRegionByName(const std::string& region_name) const {
  auto it = region_name_to_id_.find(region_name);
  if (it == region_name_to_id_.end()) {
    return nullptr;
  }
  return GetRegion(it->second);
}

std::shared_ptr<engine::renderer::hal::Texture2D> VisualCatalog::GetTexture(
    std::uint32_t texture_id) const {
  if (texture_id == 0 || static_cast<std::size_t>(texture_id) > textures_.size()) {
    return nullptr;
  }
  return textures_[static_cast<std::size_t>(texture_id - 1u)];
}

const std::string& VisualCatalog::GetTexturePath(std::uint32_t texture_id) const {
  if (texture_id == 0 || static_cast<std::size_t>(texture_id) > texture_paths_.size()) {
    return EmptyString();
  }
  return texture_paths_[static_cast<std::size_t>(texture_id - 1u)];
}

void VisualCatalog::Clear() {
  regions_.clear();
  region_name_to_id_.clear();
  visuals_.clear();
  visual_name_to_id_.clear();
  textures_.clear();
  texture_paths_.clear();
  path_to_texture_id_.clear();
}

bool EquipVisual(CompositeSprite* sprite, const RigRegistry& rigs, const VisualCatalog& catalog,
                 std::uint32_t visual_id, std::uint16_t palette_override,
                 std::int8_t z_bias_override) {
  if (sprite == nullptr) {
    return false;
  }
  const VisualEntry* entry = catalog.GetVisual(visual_id);
  const SocketRig* rig = rigs.GetRig(sprite->rig_id);
  if (entry == nullptr || rig == nullptr) {
    return false;
  }
  if (entry->rig_id != kInvalidRigId && entry->rig_id != rig->id) {
    return false;
  }
  if (!entry->rig_name.empty() && entry->rig_name != rig->name) {
    return false;
  }

  std::uint8_t layer_idx = entry->layer_index;
  if (layer_idx == kInvalidLayerIndex) {
    layer_idx = rig->TryFindLayerIndex(entry->layer_name);
  }
  if (layer_idx == kInvalidLayerIndex ||
      static_cast<std::size_t>(layer_idx) >= kMaxCompositeLayers ||
      static_cast<std::size_t>(layer_idx) >= rig->layer_names.size()) {
    return false;
  }

  std::uint16_t sock_id = entry->socket_id;
  if (entry->mode == SlotBindingMode::kSocketSprite) {
    if (sock_id == kInvalidSocketId) {
      sock_id = rig->TryFindSocketId(entry->socket_name);
    }
    if (sock_id == kInvalidSocketId ||
        static_cast<std::size_t>(sock_id) >= rig->socket_names.size()) {
      return false;
    }
  }

  LayerSlot& slot = sprite->layers[static_cast<std::size_t>(layer_idx)];
  slot.mode = entry->mode;
  slot.visual_id = entry->id;
  slot.texture_id = entry->texture_id;
  slot.region_id = entry->region_id;
  slot.socket_id = sock_id;
  slot.palette_id = (palette_override != 0) ? palette_override : entry->default_palette_id;
  const int raw_zb = (z_bias_override != 0) ? static_cast<int>(z_bias_override)
                                            : static_cast<int>(entry->default_z_bias);
  slot.z_bias = static_cast<std::int8_t>(
      std::clamp(raw_zb, static_cast<int>(kMinZBias), static_cast<int>(kMaxZBias)));
  slot.tint = entry->default_tint;
  slot.visible = true;
  return true;
}

bool EquipVisualByName(CompositeSprite* sprite, const RigRegistry& rigs,
                       const VisualCatalog& catalog, const std::string& visual_name,
                       std::uint16_t palette_override, std::int8_t z_bias_override) {
  const VisualEntry* entry = catalog.FindVisualByName(visual_name);
  if (entry == nullptr) {
    return false;
  }
  return EquipVisual(sprite, rigs, catalog, entry->id, palette_override, z_bias_override);
}

bool UnequipLayer(CompositeSprite* sprite, std::uint8_t layer_index) {
  if (sprite == nullptr || static_cast<std::size_t>(layer_index) >= kMaxCompositeLayers) {
    return false;
  }
  sprite->layers[static_cast<std::size_t>(layer_index)] = LayerSlot{};
  return true;
}

bool UnequipLayerByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& layer_name) {
  if (sprite == nullptr) {
    return false;
  }
  const SocketRig* rig = rigs.GetRig(sprite->rig_id);
  if (rig == nullptr) {
    return false;
  }
  const std::uint8_t idx = rig->TryFindLayerIndex(layer_name);
  if (idx == kInvalidLayerIndex) {
    return false;
  }
  return UnequipLayer(sprite, idx);
}

bool SetAnimation(CompositeSprite* sprite, const RigRegistry& rigs, std::uint16_t clip_id,
                  bool restart) {
  if (sprite == nullptr) {
    return false;
  }
  const SocketRig* rig = rigs.GetRig(sprite->rig_id);
  if (rig == nullptr) {
    return false;
  }
  const ClipMeta* clip = rig->GetClip(clip_id);
  if (clip == nullptr) {
    return false;
  }
  if (!restart && sprite->clip_id == clip_id) {
    return true;
  }
  sprite->clip_id = clip_id;
  sprite->frame_index = 0;
  sprite->frame_timer = 0.0f;
  sprite->loop = clip->loop;
  sprite->finished = false;
  return true;
}

bool SetAnimationByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& clip_name, bool restart) {
  if (sprite == nullptr) {
    return false;
  }
  const SocketRig* rig = rigs.GetRig(sprite->rig_id);
  if (rig == nullptr) {
    return false;
  }
  std::uint16_t clip_id = 0;
  if (!rig->TryFindClipId(clip_name, &clip_id)) {
    return false;
  }
  return SetAnimation(sprite, rigs, clip_id, restart);
}

}  // namespace engine::renderer::sprites
