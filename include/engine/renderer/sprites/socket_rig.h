#ifndef ENGINE_RENDERER_SPRITES_SOCKET_RIG_H_
#define ENGINE_RENDERER_SPRITES_SOCKET_RIG_H_

#include "engine/math/vector2.h"
#include "engine/renderer/sprites/composite_sprite.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::renderer::sprites {

/**
 * @brief Resolved attachment socket pose for one frame in OpenGL Y-up pixel offsets
 * relative to the rig's foot pivot.
 */
struct FrameSocketPose {
  engine::math::Vector2 offset_px{0.0f, 0.0f};
  float rotation_deg = 0.0f;
  std::int8_t z_bias = 0;
  bool visible = false;
};

/**
 * @brief Frame-triggered animation event marker stored on a ClipMeta.
 */
struct ClipEventMarker {
  std::uint16_t frame_index = 0;
  std::string event_name;
};

/**
 * @brief Animation clip metadata defined inside a SocketRig manifest.
 */
struct ClipMeta {
  std::uint16_t id = 0;
  std::string name;
  std::uint16_t start_col = 0;
  std::uint16_t frame_count = 1;
  float fps = 8.0f;
  bool loop = true;
  std::vector<ClipEventMarker> events;
};

/**
 * @brief Data-driven rig definition loaded from a `*.sockets.json` file.
 *
 * All directions, layers, socket names, draw orders, and frame socket poses are
 * populated from JSON with zero hardcoded genre types.
 */
struct SocketRig {
  std::uint16_t id = kInvalidRigId;
  std::string name;
  engine::math::Vector2 frame_size_px{48.0f, 48.0f};
  engine::math::Vector2 foot_pivot_px{24.0f, 48.0f};
  engine::math::Vector2 foot_pivot_norm_gl{0.5f, 0.0f};
  std::uint16_t sheet_cols = 1;
  std::uint16_t sheet_rows = 1;

  std::vector<std::string> directions;
  std::vector<std::string> layer_names;
  std::vector<std::string> socket_names;
  std::vector<std::vector<std::uint8_t>> draw_order;

  std::vector<ClipMeta> clips;
  std::vector<std::uint32_t> clip_pose_offsets;
  std::vector<FrameSocketPose> poses;

  std::uint8_t TryFindLayerIndex(const std::string& layer_name) const;
  std::uint16_t TryFindSocketId(const std::string& socket_name) const;
  bool TryFindDirectionIndex(const std::string& direction_name, std::uint16_t* out_idx) const;
  bool TryFindClipId(const std::string& clip_name, std::uint16_t* out_clip_id) const;

  const ClipMeta* GetClip(std::uint16_t clip_id) const;
  const FrameSocketPose& GetPose(std::uint16_t clip_id, std::uint16_t dir_idx,
                                 std::uint16_t frame_idx, std::uint16_t socket_id) const;
  const std::vector<std::uint8_t>* GetDrawOrder(std::uint16_t dir_idx) const;
};

/**
 * @brief Registry holding loaded SocketRig definitions keyed by numeric ID and name.
 */
class RigRegistry {
 public:
  bool LoadSocketsFile(const std::string& path, std::uint16_t* out_rig_id = nullptr,
                       std::string* out_error = nullptr);
  bool LoadSocketsJson(const std::string& json_text, std::uint16_t* out_rig_id = nullptr,
                       std::string* out_error = nullptr);
  std::uint16_t RegisterRig(SocketRig rig);

  const SocketRig* GetRig(std::uint16_t rig_id) const;
  const SocketRig* FindRigByName(const std::string& name) const;
  void Clear();

 private:
  std::vector<SocketRig> rigs_;
  std::unordered_map<std::string, std::uint16_t> name_to_id_;
};

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_SOCKET_RIG_H_
