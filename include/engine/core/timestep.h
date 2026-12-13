#ifndef ENGINE_CORE_TIMESTEP_H_
#define ENGINE_CORE_TIMESTEP_H_

#include <algorithm>
#include <cmath>

namespace engine::core {

/**
 * @brief Represents frame delta time with conversions between seconds and milliseconds.
 */
class Timestep {
 public:
  constexpr explicit Timestep(float time_seconds = 0.0f) : time_seconds_(time_seconds) {}

  constexpr operator float() const {
    return time_seconds_;
  }

  constexpr float GetSeconds() const {
    return time_seconds_;
  }
  constexpr float GetMilliseconds() const {
    return time_seconds_ * 1000.0f;
  }

 private:
  float time_seconds_ = 0.0f;
};

/**
 * @brief Deterministic fixed-timestep simulation accumulator with hitch clamping
 * and per-frame step capping to prevent spiral-of-death.
 */
struct FixedTimestepAccumulator {
  float fixed_dt = 1.0f / 60.0f;
  float max_frame_dt = 0.25f;
  int max_steps_per_frame = 8;
  float accumulator = 0.0f;

  float ClampFrameDt(float raw_dt) const {
    if (!std::isfinite(raw_dt) || raw_dt <= 0.0f) {
      return 0.0f;
    }
    if (max_frame_dt > 0.0f && raw_dt > max_frame_dt) {
      return max_frame_dt;
    }
    return raw_dt;
  }

  template <typename StepFn>
  int Advance(float raw_dt, StepFn&& on_fixed_step, float* out_clamped_dt = nullptr) {
    const float clamped = ClampFrameDt(raw_dt);
    if (out_clamped_dt != nullptr) {
      *out_clamped_dt = clamped;
    }
    if (fixed_dt <= 0.0f || clamped <= 0.0f) {
      return 0;
    }

    accumulator += clamped;
    int steps = 0;
    while (accumulator >= fixed_dt && (max_steps_per_frame <= 0 || steps < max_steps_per_frame)) {
      on_fixed_step(fixed_dt);
      accumulator -= fixed_dt;
      ++steps;
    }

    // Discard excess debt if we hit the per-frame step cap to prevent spiral-of-death.
    if (max_steps_per_frame > 0 && steps >= max_steps_per_frame && accumulator >= fixed_dt) {
      accumulator = 0.0f;
    }
    return steps;
  }

  float GetAlpha() const {
    if (fixed_dt <= 0.0f) {
      return 0.0f;
    }
    return std::clamp(accumulator / fixed_dt, 0.0f, 1.0f);
  }

  void Reset() {
    accumulator = 0.0f;
  }
};

}  // namespace engine::core

#endif  // ENGINE_CORE_TIMESTEP_H_
