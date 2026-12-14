#ifndef ENGINE_CORE_TIMER_H_
#define ENGINE_CORE_TIMER_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace engine::core {

using TimerHandle = std::uint64_t;
inline constexpr TimerHandle kInvalidTimer = 0u;

/**
 * @brief Standalone timer manager supporting one-shot (`After`) and repeating
 * (`Every`) callbacks with handle cancellation and safe re-entrant scheduling.
 */
class TimerManager {
 public:
  TimerHandle After(float delay_seconds, std::function<void()> callback);
  TimerHandle Every(float interval_seconds, std::function<void()> callback);

  bool Cancel(TimerHandle handle);
  bool IsActive(TimerHandle handle) const;

  void Update(float dt);
  void Clear();
  std::size_t GetActiveCount() const;

 private:
  struct TimerEntry {
    TimerHandle handle = kInvalidTimer;
    float remaining = 0.0f;
    float interval = 0.0f;
    bool repeating = false;
    bool cancelled = false;
    std::function<void()> callback;
  };

  std::vector<TimerEntry> timers_;
  std::vector<TimerEntry> pending_add_;
  TimerHandle next_handle_ = 1u;
  bool updating_ = false;
  bool cleared_during_update_ = false;
};

}  // namespace engine::core

#endif  // ENGINE_CORE_TIMER_H_
