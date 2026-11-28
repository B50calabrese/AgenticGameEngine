#ifndef ENGINE_RENDERER_SPRITE_ANIMATION_H_
#define ENGINE_RENDERER_SPRITE_ANIMATION_H_

#include "engine/math/vector2.h"

namespace engine::renderer {

/**
 * @brief Lightweight horizontal sprite-sheet animation state.
 */
struct SpriteAnimation {
  int frame_count = 1;
  float fps = 8.0f;
  int current_frame = 0;
  float timer = 0.0f;
  bool loop = true;

  void Update(float dt) {
    if (frame_count <= 1 || fps <= 0.0f) {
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
      }
    }
  }

  void GetFrameUVs(engine::math::Vector2* out_uv_min,
                   engine::math::Vector2* out_uv_max) const {
    const int count = frame_count > 0 ? frame_count : 1;
    const float inv = 1.0f / static_cast<float>(count);
    const float u0 = static_cast<float>(current_frame) * inv;
    const float u1 = u0 + inv;
    if (out_uv_min != nullptr) {
      *out_uv_min = {u0, 0.0f};
    }
    if (out_uv_max != nullptr) {
      *out_uv_max = {u1, 1.0f};
    }
  }

  void Reset() {
    current_frame = 0;
    timer = 0.0f;
  }
};

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_SPRITE_ANIMATION_H_
