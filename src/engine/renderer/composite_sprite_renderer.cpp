#include "engine/renderer/sprites/composite_sprite_renderer.h"

#include "engine/renderer/draw2d/primitive_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine::renderer::sprites {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

void EmitFrameEvents(const ClipMeta& clip, std::uint16_t frame_index,
                     std::vector<CompositeAnimEvent>* out_events) {
  if (out_events == nullptr) {
    return;
  }
  for (const auto& ev : clip.events) {
    if (ev.frame_index == frame_index) {
      out_events->push_back({clip.id, frame_index, ev.event_name.c_str()});
    }
  }
}

float UnpackDepthForQueue(std::uint64_t sort_key) {
  const std::uint64_t q_shifted = sort_key >> 8u;
  const double unshifted =
      static_cast<double>(static_cast<std::int64_t>(q_shifted) - (1LL << 40)) / 65536.0;
  const std::uint8_t sub_layer = static_cast<std::uint8_t>(sort_key & 0xFFu);
  return static_cast<float>(unshifted) + static_cast<float>(sub_layer) * 0.0005f;
}

}  // namespace

std::uint64_t PackCompositeSortKey(float depth, std::uint8_t sub_layer) {
  const double clamped = std::clamp(static_cast<double>(depth), -1.6e7, 1.6e7);
  const std::int64_t quantized =
      static_cast<std::int64_t>(std::llround(clamped * 65536.0)) + (1LL << 40);
  const std::uint64_t depth_bits = static_cast<std::uint64_t>(quantized);
  return (depth_bits << 8u) | static_cast<std::uint64_t>(sub_layer);
}

void AdvanceCompositeAnimation(CompositeSprite* sprite, const RigRegistry& rigs, float dt,
                               std::vector<CompositeAnimEvent>* out_events) {
  if (out_events != nullptr) {
    out_events->clear();
  }
  if (sprite == nullptr || dt <= 0.0f || sprite->playback_speed <= 0.0f || sprite->finished) {
    return;
  }
  const SocketRig* rig = rigs.GetRig(sprite->rig_id);
  if (rig == nullptr) {
    return;
  }
  const ClipMeta* clip = rig->GetClip(sprite->clip_id);
  if (clip == nullptr || clip->frame_count <= 1 || clip->fps <= 0.0f) {
    return;
  }

  if (sprite->frame_index >= clip->frame_count) {
    sprite->frame_index = 0;
  }

  const float frame_dur = 1.0f / clip->fps;
  sprite->frame_timer += dt * sprite->playback_speed;

  while (sprite->frame_timer >= frame_dur) {
    sprite->frame_timer -= frame_dur;
    if (sprite->frame_index + 1u < clip->frame_count) {
      ++sprite->frame_index;
      EmitFrameEvents(*clip, sprite->frame_index, out_events);
    } else if (sprite->loop && clip->loop) {
      sprite->frame_index = 0;
      EmitFrameEvents(*clip, sprite->frame_index, out_events);
    } else {
      sprite->finished = true;
      sprite->frame_timer = 0.0f;
      break;
    }
  }
}

std::size_t BuildCompositeDrawList(const CompositeSprite& sprite, const RigRegistry& rigs,
                                   const VisualCatalog& catalog,
                                   const engine::math::Vector2& origin_pos, float depth,
                                   float scale, std::vector<CompositeQuad>* out_quads) {
  if (out_quads == nullptr) {
    return 0;
  }
  const SocketRig* rig = rigs.GetRig(sprite.rig_id);
  if (rig == nullptr || rig->directions.empty()) {
    return 0;
  }
  const ClipMeta* clip = rig->GetClip(sprite.clip_id);
  if (clip == nullptr) {
    return 0;
  }

  const std::uint16_t dir_idx =
      (sprite.facing_idx < rig->directions.size()) ? sprite.facing_idx : 0u;
  const std::uint16_t frame_idx =
      (clip->frame_count > 0) ? (sprite.frame_index % clip->frame_count) : 0u;
  const std::vector<std::uint8_t>* draw_order = rig->GetDrawOrder(dir_idx);
  if (draw_order == nullptr || draw_order->empty()) {
    return 0;
  }

  const std::size_t start_count = out_quads->size();

  for (std::size_t order_slot = 0; order_slot < draw_order->size(); ++order_slot) {
    const std::uint8_t layer_idx = (*draw_order)[order_slot];
    if (static_cast<std::size_t>(layer_idx) >= kMaxCompositeLayers) {
      continue;
    }
    const LayerSlot& slot = sprite.layers[static_cast<std::size_t>(layer_idx)];
    if (!slot.visible || slot.mode == SlotBindingMode::kEmpty) {
      continue;
    }
    const AtlasRegion* region = catalog.GetRegion(slot.region_id);
    if (region == nullptr) {
      continue;
    }

    CompositeQuad quad;
    quad.texture_id = (slot.texture_id != 0) ? slot.texture_id : region->texture_id;
    quad.texture = catalog.GetTexture(quad.texture_id);
    quad.tint = slot.tint;
    quad.palette_id = slot.palette_id;
    quad.layer_index = layer_idx;

    int effective_z_bias = static_cast<int>(slot.z_bias);

    if (slot.mode == SlotBindingMode::kSyncedSheet) {
      const std::uint16_t cols = (region->cols > 0) ? region->cols : rig->sheet_cols;
      const std::uint16_t rows = (region->rows > 0) ? region->rows : rig->sheet_rows;
      const std::uint16_t col =
          static_cast<std::uint16_t>((clip->start_col + frame_idx) % (cols > 0 ? cols : 1u));
      const std::uint16_t row = (dir_idx < rows) ? dir_idx : 0u;

      const float du = (region->uv_max.x - region->uv_min.x) / static_cast<float>(cols);
      const float dv = (region->uv_max.y - region->uv_min.y) / static_cast<float>(rows);
      const float u0 = region->uv_min.x + static_cast<float>(col) * du;
      const float u1 = u0 + du;
      const float v1 = region->uv_max.y - static_cast<float>(row) * dv;
      const float v0 = v1 - dv;

      const engine::math::Vector2 cell_px =
          (region->cell_size_px.x > 0.0f && region->cell_size_px.y > 0.0f) ? region->cell_size_px
                                                                           : rig->frame_size_px;

      quad.position = origin_pos;
      quad.size = {cell_px.x * scale, cell_px.y * scale};
      quad.uv_min = {u0, v0};
      quad.uv_max = {u1, v1};
      quad.pivot = rig->foot_pivot_norm_gl;
      quad.flip_x = sprite.mirror_x;
      if (sprite.mirror_x) {
        quad.pivot.x = 1.0f - quad.pivot.x;
      }
      quad.rotation_radians = 0.0f;
    } else {
      const FrameSocketPose& pose = rig->GetPose(clip->id, dir_idx, frame_idx, slot.socket_id);
      if (!pose.visible) {
        continue;
      }

      float off_x = pose.offset_px.x;
      const float off_y = pose.offset_px.y;
      float rot_rad = pose.rotation_deg * kDegToRad;
      quad.pivot = region->pivot_norm;
      quad.flip_x = sprite.mirror_x;

      if (sprite.mirror_x) {
        off_x = -off_x;
        quad.pivot.x = 1.0f - quad.pivot.x;
        rot_rad = -rot_rad;
      }

      quad.position = {origin_pos.x + off_x * scale, origin_pos.y + off_y * scale};
      quad.size = {region->size_px.x * scale, region->size_px.y * scale};
      quad.uv_min = region->uv_min;
      quad.uv_max = region->uv_max;
      quad.rotation_radians = rot_rad;
      effective_z_bias += static_cast<int>(pose.z_bias);
    }

    effective_z_bias =
        std::clamp(effective_z_bias, static_cast<int>(kMinZBias), static_cast<int>(kMaxZBias));
    const int raw_sub = 64 + static_cast<int>(order_slot) * 2 + effective_z_bias * 3;
    quad.sub_layer = static_cast<std::uint8_t>(std::clamp(raw_sub, 0, 255));
    quad.sort_key = PackCompositeSortKey(depth, quad.sub_layer);

    out_quads->push_back(std::move(quad));
  }

  const std::size_t appended = out_quads->size() - start_count;
  if (appended > 1) {
    std::stable_sort(
        out_quads->begin() + static_cast<std::ptrdiff_t>(start_count), out_quads->end(),
        [](const CompositeQuad& a, const CompositeQuad& b) { return a.sort_key < b.sort_key; });
  }
  return appended;
}

void SubmitCompositeQuads(const std::vector<CompositeQuad>& quads,
                          engine::renderer::draw2d::RenderQueue* queue) {
  for (const auto& q : quads) {
    engine::renderer::draw2d::SpriteDrawParams params;
    params.uv_min = q.uv_min;
    params.uv_max = q.uv_max;
    params.pivot = q.pivot;
    params.rotation_radians = q.rotation_radians;
    params.tint = q.tint;
    params.flip_x = q.flip_x;
    params.flip_y = q.flip_y;
    params.anchor_at_pivot = true;

    if (queue != nullptr) {
      queue->SubmitTexturedQuad(q.position, q.size, q.texture, params,
                                UnpackDepthForQueue(q.sort_key));
    } else {
      engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(q.position, q.size, q.texture,
                                                                    params);
    }
  }
}

void SubmitCompositeSprite(const CompositeSprite& sprite, const RigRegistry& rigs,
                           const VisualCatalog& catalog, const engine::math::Vector2& origin_pos,
                           float depth, float scale, std::vector<CompositeQuad>* scratch_quads,
                           engine::renderer::draw2d::RenderQueue* queue) {
  if (scratch_quads == nullptr) {
    return;
  }
  scratch_quads->clear();
  BuildCompositeDrawList(sprite, rigs, catalog, origin_pos, depth, scale, scratch_quads);
  SubmitCompositeQuads(*scratch_quads, queue);
}

SocketTransform QuerySocketTransform(const CompositeSprite& sprite, const RigRegistry& rigs,
                                     std::uint16_t socket_id,
                                     const engine::math::Vector2& origin_pos, float scale) {
  SocketTransform out;
  const SocketRig* rig = rigs.GetRig(sprite.rig_id);
  if (rig == nullptr || rig->directions.empty()) {
    return out;
  }
  const ClipMeta* clip = rig->GetClip(sprite.clip_id);
  if (clip == nullptr) {
    return out;
  }
  const std::uint16_t dir_idx =
      (sprite.facing_idx < rig->directions.size()) ? sprite.facing_idx : 0u;
  const std::uint16_t frame_idx =
      (clip->frame_count > 0) ? (sprite.frame_index % clip->frame_count) : 0u;

  const FrameSocketPose& pose = rig->GetPose(clip->id, dir_idx, frame_idx, socket_id);
  out.visible = pose.visible;
  if (!pose.visible) {
    return out;
  }
  const float off_x = sprite.mirror_x ? -pose.offset_px.x : pose.offset_px.x;
  out.position = {origin_pos.x + off_x * scale, origin_pos.y + pose.offset_px.y * scale};
  out.rotation_deg = sprite.mirror_x ? (180.0f - pose.rotation_deg) : pose.rotation_deg;
  return out;
}

SocketTransform QuerySocketTransformByName(const CompositeSprite& sprite, const RigRegistry& rigs,
                                           const std::string& socket_name,
                                           const engine::math::Vector2& origin_pos, float scale) {
  const SocketRig* rig = rigs.GetRig(sprite.rig_id);
  if (rig == nullptr) {
    return SocketTransform{};
  }
  const std::uint16_t socket_id = rig->TryFindSocketId(socket_name);
  if (socket_id == kInvalidSocketId) {
    return SocketTransform{};
  }
  return QuerySocketTransform(sprite, rigs, socket_id, origin_pos, scale);
}

}  // namespace engine::renderer::sprites
