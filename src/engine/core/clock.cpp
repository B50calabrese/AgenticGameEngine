#include "engine/core/clock.h"

#include <cmath>

namespace engine::core {

namespace {

float SanitizeSeconds(float seconds) {
  if (!std::isfinite(seconds) || seconds < 0.0f) {
    return 0.0f;
  }
  return seconds;
}

}  // namespace

Clock::Clock() : start_time_(std::chrono::steady_clock::now()), last_tick_time_(start_time_) {}

Timestep Clock::Tick() {
  const auto current_time = std::chrono::steady_clock::now();
  const std::chrono::duration<float> delta = current_time - last_tick_time_;
  last_tick_time_ = current_time;
  return Timestep(SanitizeSeconds(delta.count()));
}

void Clock::ResetTick() {
  last_tick_time_ = std::chrono::steady_clock::now();
}

float Clock::GetTotalElapsedSeconds() const {
  const auto current_time = std::chrono::steady_clock::now();
  const std::chrono::duration<float> elapsed = current_time - start_time_;
  return SanitizeSeconds(elapsed.count());
}

}  // namespace engine::core
