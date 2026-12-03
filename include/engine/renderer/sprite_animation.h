#ifndef ENGINE_RENDERER_SPRITE_ANIMATION_H_
#define ENGINE_RENDERER_SPRITE_ANIMATION_H_

#include "engine/math/vector2.h"

#include <string>

namespace engine::renderer {

/**
 * @brief Lightweight single-row or multi-row sprite-sheet animation clip state
 * with non-looping completion detection and optional auto-transition.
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

  void Update(float dt) {
    just_finished = false;
    if (frame_count <= 1 || fps <= 0.0f) {
      return;
    }
    if (!loop && finished) {
      return;
    }

    timer += dt;
    const float frame_duration = 1.0f / fps;
    while (timer >= frame_duration) {
      timer -= frame_duration;
      if (current_frame + 1 < frame_count) {
        ++current_frame;
      } else if (loop) {
        current_frame = 0;
      } else {
        finished = true;
        just_finished = true;
        timer = 0.0f;
        break;
      }
    }
  }

  void GetFrameUVs(engine::math::Vector2* out_uv_min, engine::math::Vector2* out_uv_max) const {
    const int count = frame_count > 0 ? frame_count : 1;
    const int rows = total_rows > 0 ? total_rows : 1;
    const int clamped_row = (row >= 0 && row < rows) ? row : 0;

    const float inv_u = 1.0f / static_cast<float>(count);
    const float inv_v = 1.0f / static_cast<float>(rows);

    const float u0 = static_cast<float>(current_frame) * inv_u;
    const float u1 = u0 + inv_u;
    const float v0 = static_cast<float>(clamped_row) * inv_v;
    const float v1 = v0 + inv_v;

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
  }
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SPRITE_ANIMATION_H_
