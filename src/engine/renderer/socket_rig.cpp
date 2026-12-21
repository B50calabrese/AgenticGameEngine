#include "engine/renderer/sprites/socket_rig.h"

#include "engine/assets/asset_manager.h"
#include "engine/internal/mini_json.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>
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

bool ReadVec2(const JsonValue* val, const char* field_name, engine::math::Vector2* out_vec,
              std::string* out_error) {
  if (val == nullptr || !val->IsArray() || val->array_val.size() != 2 ||
      !val->array_val[0].IsNumber() || !val->array_val[1].IsNumber()) {
    return SetErr(out_error,
                  std::string("Invalid or missing 2-element array for '") + field_name + "'");
  }
  out_vec->x = static_cast<float>(val->array_val[0].number_val);
  out_vec->y = static_cast<float>(val->array_val[1].number_val);
  return true;
}

bool ReadInt(const JsonValue* val, const char* field_name, int* out_val, std::string* out_error) {
  if (val == nullptr || !val->IsNumber()) {
    return SetErr(out_error, std::string("Expected integer for '") + field_name + "'");
  }
  *out_val = static_cast<int>(val->number_val);
  return true;
}

const FrameSocketPose& EmptySocketPose() {
  static const FrameSocketPose kEmpty{};
  return kEmpty;
}

}  // namespace

std::uint8_t SocketRig::TryFindLayerIndex(const std::string& layer_name) const {
  for (std::size_t i = 0; i < layer_names.size() && i < kMaxCompositeLayers; ++i) {
    if (layer_names[i] == layer_name) {
      return static_cast<std::uint8_t>(i);
    }
  }
  return kInvalidLayerIndex;
}

std::uint16_t SocketRig::TryFindSocketId(const std::string& socket_name) const {
  for (std::size_t i = 0; i < socket_names.size(); ++i) {
    if (socket_names[i] == socket_name) {
      return static_cast<std::uint16_t>(i);
    }
  }
  return kInvalidSocketId;
}

bool SocketRig::TryFindDirectionIndex(const std::string& direction_name,
                                      std::uint16_t* out_idx) const {
  for (std::size_t i = 0; i < directions.size(); ++i) {
    if (directions[i] == direction_name) {
      if (out_idx != nullptr) {
        *out_idx = static_cast<std::uint16_t>(i);
      }
      return true;
    }
  }
  return false;
}

bool SocketRig::TryFindClipId(const std::string& clip_name, std::uint16_t* out_clip_id) const {
  for (const auto& clip : clips) {
    if (clip.name == clip_name) {
      if (out_clip_id != nullptr) {
        *out_clip_id = clip.id;
      }
      return true;
    }
  }
  return false;
}

const ClipMeta* SocketRig::GetClip(std::uint16_t clip_id) const {
  if (static_cast<std::size_t>(clip_id) >= clips.size()) {
    return nullptr;
  }
  return &clips[static_cast<std::size_t>(clip_id)];
}

const FrameSocketPose& SocketRig::GetPose(std::uint16_t clip_id, std::uint16_t dir_idx,
                                          std::uint16_t frame_idx, std::uint16_t socket_id) const {
  const ClipMeta* clip = GetClip(clip_id);
  if (clip == nullptr || static_cast<std::size_t>(clip_id) >= clip_pose_offsets.size()) {
    return EmptySocketPose();
  }
  if (static_cast<std::size_t>(dir_idx) >= directions.size() || frame_idx >= clip->frame_count ||
      static_cast<std::size_t>(socket_id) >= socket_names.size()) {
    return EmptySocketPose();
  }
  const std::size_t socket_count = socket_names.size();
  const std::size_t base = static_cast<std::size_t>(clip_pose_offsets[clip_id]);
  const std::size_t idx =
      base + ((static_cast<std::size_t>(dir_idx) * clip->frame_count + frame_idx) * socket_count +
              static_cast<std::size_t>(socket_id));
  if (idx >= poses.size()) {
    return EmptySocketPose();
  }
  return poses[idx];
}

const std::vector<std::uint8_t>* SocketRig::GetDrawOrder(std::uint16_t dir_idx) const {
  if (static_cast<std::size_t>(dir_idx) >= draw_order.size()) {
    return nullptr;
  }
  return &draw_order[static_cast<std::size_t>(dir_idx)];
}

bool RigRegistry::LoadSocketsFile(const std::string& path, std::uint16_t* out_rig_id,
                                  std::string* out_error) {
  const std::string resolved = engine::assets::AssetManager::ResolvePath(path);
  std::ifstream in(resolved);
  if (!in.is_open()) {
    return SetErr(out_error, "Failed to open sockets manifest: " + resolved);
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return LoadSocketsJson(ss.str(), out_rig_id, out_error);
}

bool RigRegistry::LoadSocketsJson(const std::string& json_text, std::uint16_t* out_rig_id,
                                  std::string* out_error) {
  JsonValue root;
  if (!engine::internal::ParseJson(json_text, &root, out_error)) {
    return false;
  }
  if (!root.IsObject()) {
    return SetErr(out_error, "Sockets manifest root must be a JSON object");
  }

  SocketRig rig;
  const JsonValue* rig_id_val = root.Find("rig_id");
  if (rig_id_val == nullptr || !rig_id_val->IsString() || rig_id_val->string_val.empty()) {
    return SetErr(out_error, "Sockets manifest missing non-empty string 'rig_id'");
  }
  rig.name = rig_id_val->string_val;

  if (!ReadVec2(root.Find("frame_size_px"), "frame_size_px", &rig.frame_size_px, out_error) ||
      rig.frame_size_px.x <= 0.0f || rig.frame_size_px.y <= 0.0f) {
    return SetErr(out_error, "'frame_size_px' must contain positive dimensions");
  }
  if (!ReadVec2(root.Find("foot_pivot_px"), "foot_pivot_px", &rig.foot_pivot_px, out_error)) {
    return false;
  }
  rig.foot_pivot_norm_gl = {rig.foot_pivot_px.x / rig.frame_size_px.x,
                            1.0f - (rig.foot_pivot_px.y / rig.frame_size_px.y)};

  int sheet_cols = 0;
  int sheet_rows = 0;
  if (!ReadInt(root.Find("sheet_cols"), "sheet_cols", &sheet_cols, out_error) || sheet_cols <= 0) {
    return SetErr(out_error, "'sheet_cols' must be a positive integer");
  }
  if (!ReadInt(root.Find("sheet_rows"), "sheet_rows", &sheet_rows, out_error) || sheet_rows <= 0) {
    return SetErr(out_error, "'sheet_rows' must be a positive integer");
  }
  rig.sheet_cols = static_cast<std::uint16_t>(sheet_cols);
  rig.sheet_rows = static_cast<std::uint16_t>(sheet_rows);

  const JsonValue* dirs_val = root.Find("directions");
  if (dirs_val == nullptr || !dirs_val->IsArray() || dirs_val->array_val.empty()) {
    return SetErr(out_error, "Sockets manifest requires non-empty 'directions' array");
  }
  {
    std::unordered_set<std::string> seen_dirs;
    for (const auto& d : dirs_val->array_val) {
      if (!d.IsString() || d.string_val.empty()) {
        return SetErr(out_error, "'directions' entries must be non-empty strings");
      }
      if (!seen_dirs.insert(d.string_val).second) {
        return SetErr(out_error, "Duplicate direction name: " + d.string_val);
      }
      rig.directions.push_back(d.string_val);
    }
  }
  if (rig.directions.size() != static_cast<std::size_t>(rig.sheet_rows)) {
    return SetErr(out_error, "Direction count does not match 'sheet_rows'");
  }

  const JsonValue* layers_val = root.Find("layers");
  if (layers_val == nullptr || !layers_val->IsArray() || layers_val->array_val.empty()) {
    return SetErr(out_error, "Sockets manifest requires non-empty 'layers' array");
  }
  if (layers_val->array_val.size() > kMaxCompositeLayers) {
    return SetErr(out_error, "Layer count exceeds kMaxCompositeLayers (16)");
  }
  {
    std::unordered_set<std::string> seen_layers;
    for (const auto& l : layers_val->array_val) {
      if (!l.IsString() || l.string_val.empty()) {
        return SetErr(out_error, "'layers' entries must be non-empty strings");
      }
      if (!seen_layers.insert(l.string_val).second) {
        return SetErr(out_error, "Duplicate layer name: " + l.string_val);
      }
      rig.layer_names.push_back(l.string_val);
    }
  }

  const JsonValue* sockets_val = root.Find("sockets");
  if (sockets_val != nullptr) {
    if (!sockets_val->IsArray()) {
      return SetErr(out_error, "'sockets' must be an array of strings");
    }
    std::unordered_set<std::string> seen_sockets;
    for (const auto& s : sockets_val->array_val) {
      if (!s.IsString() || s.string_val.empty()) {
        return SetErr(out_error, "'sockets' entries must be non-empty strings");
      }
      if (!seen_sockets.insert(s.string_val).second) {
        return SetErr(out_error, "Duplicate socket name: " + s.string_val);
      }
      rig.socket_names.push_back(s.string_val);
    }
  }

  const JsonValue* draw_order_val = root.Find("draw_order");
  if (draw_order_val == nullptr || !draw_order_val->IsObject()) {
    return SetErr(out_error, "Sockets manifest requires 'draw_order' object");
  }
  rig.draw_order.resize(rig.directions.size());
  for (std::size_t d_idx = 0; d_idx < rig.directions.size(); ++d_idx) {
    const std::string& dir_name = rig.directions[d_idx];
    const JsonValue* order_arr = draw_order_val->Find(dir_name);
    if (order_arr == nullptr || !order_arr->IsArray()) {
      return SetErr(out_error, "Missing 'draw_order' array for direction: " + dir_name);
    }
    std::unordered_set<std::uint8_t> seen_indices;
    for (const auto& item : order_arr->array_val) {
      if (!item.IsString()) {
        return SetErr(out_error, "Non-string entry in 'draw_order' for direction: " + dir_name);
      }
      const std::uint8_t layer_idx = rig.TryFindLayerIndex(item.string_val);
      if (layer_idx == kInvalidLayerIndex) {
        return SetErr(out_error,
                      "Unknown layer name '" + item.string_val + "' in draw_order for " + dir_name);
      }
      if (!seen_indices.insert(layer_idx).second) {
        return SetErr(out_error,
                      "Duplicate layer '" + item.string_val + "' in draw_order for " + dir_name);
      }
      rig.draw_order[d_idx].push_back(layer_idx);
    }
  }

  const JsonValue* clips_val = root.Find("clips");
  if (clips_val == nullptr || !clips_val->IsArray() || clips_val->array_val.empty()) {
    return SetErr(out_error, "Sockets manifest requires non-empty 'clips' array");
  }
  std::unordered_set<std::string> seen_clips;
  std::size_t total_pose_slots = 0;
  for (std::size_t c_idx = 0; c_idx < clips_val->array_val.size(); ++c_idx) {
    const JsonValue& c_obj = clips_val->array_val[c_idx];
    if (!c_obj.IsObject()) {
      return SetErr(out_error, "Clip entry must be an object");
    }
    ClipMeta clip;
    clip.id = static_cast<std::uint16_t>(c_idx);
    const JsonValue* cname = c_obj.Find("name");
    if (cname == nullptr || !cname->IsString() || cname->string_val.empty()) {
      return SetErr(out_error, "Clip missing non-empty 'name'");
    }
    if (!seen_clips.insert(cname->string_val).second) {
      return SetErr(out_error, "Duplicate clip name: " + cname->string_val);
    }
    clip.name = cname->string_val;

    int start_col = 0;
    int frame_count = 0;
    if (!ReadInt(c_obj.Find("start_col"), "start_col", &start_col, out_error) || start_col < 0) {
      return SetErr(out_error, "Clip '" + clip.name + "' invalid start_col");
    }
    if (!ReadInt(c_obj.Find("frame_count"), "frame_count", &frame_count, out_error) ||
        frame_count <= 0) {
      return SetErr(out_error, "Clip '" + clip.name + "' frame_count must be > 0");
    }
    if (start_col + frame_count > sheet_cols) {
      return SetErr(out_error, "Clip '" + clip.name + "' columns exceed sheet_cols");
    }
    clip.start_col = static_cast<std::uint16_t>(start_col);
    clip.frame_count = static_cast<std::uint16_t>(frame_count);

    if (const JsonValue* fps_val = c_obj.Find("fps")) {
      if (!fps_val->IsNumber() || fps_val->number_val <= 0.0) {
        return SetErr(out_error, "Clip '" + clip.name + "' fps must be > 0");
      }
      clip.fps = static_cast<float>(fps_val->number_val);
    }
    if (const JsonValue* loop_val = c_obj.Find("loop")) {
      if (!loop_val->IsBool()) {
        return SetErr(out_error, "Clip '" + clip.name + "' loop must be boolean");
      }
      clip.loop = loop_val->bool_val;
    }

    if (const JsonValue* ev_val = c_obj.Find("events")) {
      if (!ev_val->IsArray()) {
        return SetErr(out_error, "Clip '" + clip.name + "' events must be an array");
      }
      for (const auto& e_obj : ev_val->array_val) {
        if (!e_obj.IsObject()) {
          return SetErr(out_error, "Clip event entry must be an object");
        }
        int ev_frame = 0;
        if (!ReadInt(e_obj.Find("frame"), "events[].frame", &ev_frame, out_error) || ev_frame < 0 ||
            ev_frame >= frame_count) {
          return SetErr(out_error, "Clip '" + clip.name + "' event frame out of bounds");
        }
        const JsonValue* ev_name = e_obj.Find("event");
        if (ev_name == nullptr || !ev_name->IsString() || ev_name->string_val.empty()) {
          return SetErr(out_error, "Clip '" + clip.name + "' event missing non-empty 'event'");
        }
        clip.events.push_back({static_cast<std::uint16_t>(ev_frame), ev_name->string_val});
      }
    }

    rig.clip_pose_offsets.push_back(static_cast<std::uint32_t>(total_pose_slots));
    total_pose_slots +=
        rig.directions.size() * static_cast<std::size_t>(frame_count) * rig.socket_names.size();
    rig.clips.push_back(std::move(clip));
  }

  rig.poses.resize(total_pose_slots);

  if (const JsonValue* poses_val = root.Find("poses")) {
    if (!poses_val->IsObject()) {
      return SetErr(out_error, "'poses' must be an object");
    }
    for (const auto& clip_kv : poses_val->object_val) {
      std::uint16_t clip_id = 0;
      if (!rig.TryFindClipId(clip_kv.first, &clip_id)) {
        return SetErr(out_error, "Unknown clip name in poses: " + clip_kv.first);
      }
      const ClipMeta* clip = rig.GetClip(clip_id);
      if (!clip_kv.second.IsObject()) {
        return SetErr(out_error, "Poses entry for clip '" + clip_kv.first + "' must be an object");
      }
      for (const auto& dir_kv : clip_kv.second.object_val) {
        std::uint16_t dir_idx = 0;
        if (!rig.TryFindDirectionIndex(dir_kv.first, &dir_idx)) {
          return SetErr(out_error, "Unknown direction name in poses: " + dir_kv.first);
        }
        if (!dir_kv.second.IsObject()) {
          return SetErr(out_error,
                        "Poses entry for direction '" + dir_kv.first + "' must be object");
        }
        for (const auto& frame_kv : dir_kv.second.object_val) {
          char* end_ptr = nullptr;
          const long frame_num = std::strtol(frame_kv.first.c_str(), &end_ptr, 10);
          if (end_ptr == frame_kv.first.c_str() || *end_ptr != '\0' || frame_num < 0 ||
              frame_num >= clip->frame_count) {
            return SetErr(out_error, "Invalid or out-of-range frame index '" + frame_kv.first +
                                         "' in clip '" + clip_kv.first + "'");
          }
          if (!frame_kv.second.IsObject()) {
            return SetErr(out_error, "Frame pose map must be an object");
          }
          for (const auto& sock_kv : frame_kv.second.object_val) {
            const std::uint16_t sock_id = rig.TryFindSocketId(sock_kv.first);
            if (sock_id == kInvalidSocketId) {
              return SetErr(out_error, "Unknown socket name in poses: " + sock_kv.first);
            }
            if (!sock_kv.second.IsObject()) {
              return SetErr(out_error, "Socket pose entry must be an object");
            }
            FrameSocketPose pose;
            pose.visible = true;
            if (const JsonValue* vis_val = sock_kv.second.Find("visible")) {
              if (!vis_val->IsBool()) {
                return SetErr(out_error, "Socket pose 'visible' must be boolean");
              }
              pose.visible = vis_val->bool_val;
            }
            if (const JsonValue* pos_val = sock_kv.second.Find("pos")) {
              engine::math::Vector2 cell_pos;
              if (!ReadVec2(pos_val, "pose.pos", &cell_pos, out_error)) {
                return false;
              }
              // Convert top-left cell pixel position once at load time into OpenGL Y-up offset
              // relative to foot_pivot_px.
              pose.offset_px = {cell_pos.x - rig.foot_pivot_px.x, rig.foot_pivot_px.y - cell_pos.y};
            }
            if (const JsonValue* rot_val = sock_kv.second.Find("rot")) {
              if (!rot_val->IsNumber()) {
                return SetErr(out_error, "Socket pose 'rot' must be numeric");
              }
              pose.rotation_deg = static_cast<float>(rot_val->number_val);
            }
            if (const JsonValue* zb_val = sock_kv.second.Find("z_bias")) {
              if (!zb_val->IsNumber()) {
                return SetErr(out_error, "Socket pose 'z_bias' must be numeric");
              }
              const int raw_zb = static_cast<int>(zb_val->number_val);
              pose.z_bias = static_cast<std::int8_t>(
                  std::clamp(raw_zb, static_cast<int>(kMinZBias), static_cast<int>(kMaxZBias)));
            }

            const std::size_t socket_count = rig.socket_names.size();
            const std::size_t base = static_cast<std::size_t>(rig.clip_pose_offsets[clip_id]);
            const std::size_t dst_idx =
                base + ((static_cast<std::size_t>(dir_idx) * clip->frame_count +
                         static_cast<std::size_t>(frame_num)) *
                            socket_count +
                        static_cast<std::size_t>(sock_id));
            rig.poses[dst_idx] = pose;
          }
        }
      }
    }
  }

  const std::uint16_t assigned_id = RegisterRig(std::move(rig));
  if (out_rig_id != nullptr) {
    *out_rig_id = assigned_id;
  }
  return true;
}

std::uint16_t RigRegistry::RegisterRig(SocketRig rig) {
  auto existing = name_to_id_.find(rig.name);
  if (existing != name_to_id_.end()) {
    const std::uint16_t id = existing->second;
    rig.id = id;
    rigs_[static_cast<std::size_t>(id - 1u)] = std::move(rig);
    return id;
  }
  const std::uint16_t new_id = static_cast<std::uint16_t>(rigs_.size() + 1u);
  rig.id = new_id;
  name_to_id_[rig.name] = new_id;
  rigs_.push_back(std::move(rig));
  return new_id;
}

const SocketRig* RigRegistry::GetRig(std::uint16_t rig_id) const {
  if (rig_id == kInvalidRigId || static_cast<std::size_t>(rig_id) > rigs_.size()) {
    return nullptr;
  }
  return &rigs_[static_cast<std::size_t>(rig_id - 1u)];
}

const SocketRig* RigRegistry::FindRigByName(const std::string& name) const {
  auto it = name_to_id_.find(name);
  if (it == name_to_id_.end()) {
    return nullptr;
  }
  return GetRig(it->second);
}

void RigRegistry::Clear() {
  rigs_.clear();
  name_to_id_.clear();
}

}  // namespace engine::renderer::sprites
