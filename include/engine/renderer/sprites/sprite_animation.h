#ifndef ENGINE_RENDERER_SPRITES_SPRITE_ANIMATION_H_
#define ENGINE_RENDERER_SPRITES_SPRITE_ANIMATION_H_

#include "engine/math/vector2.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace engine::renderer::sprites {

/**
 * @brief Explicit sub-rectangle frame definition for non-uniform sprite atlases,
 * per-frame timing, and frame-triggered animation events.
 */
struct SpriteFrame {
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  float duration = 0.0f;  // <= 0 falls back to 1.0f / SpriteAnimation::fps
  std::string event_name;
};

/**
 * @brief Lightweight single-row, multi-row, or explicit-frame sprite-sheet
 * animation clip state with completion detection, auto-transition, and
 * frame-triggered events.
 */
struct SpriteAnimation {
  int frame_count = 1;
  float fps = 8.0f;
  int current_frame = 0;
  float timer = 0.0f;
  bool loop = true;
  int row = 0;
  int total_rows = 1;
  bool finished = false;
  bool just_finished = false;
  std::string next_clip;

  std::vector<SpriteFrame> frames;
  bool flip_x = false;
  bool flip_y = false;
  bool emit_unnamed_frame_events = false;
  bool frame_changed = false;
  std::vector<std::string> triggered_events;

  int GetEffectiveFrameCount() const {
    if (!frames.empty()) {
      return static_cast<int>(frames.size());
    }
    return frame_count > 0 ? frame_count : 1;
  }

  float GetFrameDuration(int index) const {
    if (!frames.empty() && index >= 0 && static_cast<std::size_t>(index) < frames.size()) {
      if (frames[static_cast<std::size_t>(index)].duration > 0.0f) {
        return frames[static_cast<std::size_t>(index)].duration;
      }
    }
    return fps > 0.0f ? (1.0f / fps) : 0.0f;
  }

  void Update(float dt) {
    just_finished = false;
    frame_changed = false;
    triggered_events.clear();

    const int effective_count = GetEffectiveFrameCount();
    if (effective_count <= 1 || dt <= 0.0f) {
      return;
    }
    if (!loop && finished) {
      return;
    }
    if (current_frame < 0 || current_frame >= effective_count) {
      current_frame = 0;
    }

    timer += dt;
    while (true) {
      const float frame_duration = GetFrameDuration(current_frame);
      if (frame_duration <= 0.0f || timer < frame_duration) {
        break;
      }
      timer -= frame_duration;

      if (current_frame + 1 < effective_count) {
        ++current_frame;
        frame_changed = true;
        RecordFrameEvent(current_frame);
      } else if (loop) {
        current_frame = 0;
        frame_changed = true;
        RecordFrameEvent(current_frame);
      } else {
        finished = true;
        just_finished = true;
        timer = 0.0f;
        break;
      }
    }
  }

  void GetFrameUVs(engine::math::Vector2* out_uv_min, engine::math::Vector2* out_uv_max) const {
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 1.0f;
    float v1 = 1.0f;

    if (!frames.empty()) {
      const int max_idx = static_cast<int>(frames.size()) - 1;
      const int clamped = std::clamp(current_frame, 0, max_idx);
      const SpriteFrame& frame = frames[static_cast<std::size_t>(clamped)];
      u0 = frame.uv_min.x;
      v0 = frame.uv_min.y;
      u1 = frame.uv_max.x;
      v1 = frame.uv_max.y;
    } else {
      const int count = frame_count > 0 ? frame_count : 1;
      const int rows = total_rows > 0 ? total_rows : 1;
      const int clamped_row = (row >= 0 && row < rows) ? row : 0;
      const int clamped_frame = std::clamp(current_frame, 0, count - 1);

      const float inv_u = 1.0f / static_cast<float>(count);
      const float inv_v = 1.0f / static_cast<float>(rows);

      u0 = static_cast<float>(clamped_frame) * inv_u;
      u1 = u0 + inv_u;
      v0 = static_cast<float>(clamped_row) * inv_v;
      v1 = v0 + inv_v;
    }

    if (flip_x) {
      std::swap(u0, u1);
    }
    if (flip_y) {
      std::swap(v0, v1);
    }

    if (out_uv_min != nullptr) {
      *out_uv_min = {u0, v0};
    }
    if (out_uv_max != nullptr) {
      *out_uv_max = {u1, v1};
    }
  }

  void Reset() {
    current_frame = 0;
    timer = 0.0f;
    finished = false;
    just_finished = false;
    frame_changed = false;
    triggered_events.clear();
  }

 private:
  void RecordFrameEvent(int frame_idx) {
    if (!frames.empty() && frame_idx >= 0 && static_cast<std::size_t>(frame_idx) < frames.size()) {
      const std::string& ev = frames[static_cast<std::size_t>(frame_idx)].event_name;
      if (!ev.empty()) {
        triggered_events.push_back(ev);
        return;
      }
    }
    if (emit_unnamed_frame_events) {
      triggered_events.push_back(std::to_string(frame_idx));
    }
  }
};

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_SPRITE_ANIMATION_H_
