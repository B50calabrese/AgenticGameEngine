#include "engine/core/timer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace engine::core {

namespace {
constexpr int kMaxRepeatFiresPerUpdate = 16;
}  // namespace

TimerHandle TimerManager::After(float delay_seconds, std::function<void()> callback) {
  if (!callback || !std::isfinite(delay_seconds)) {
    return kInvalidTimer;
  }
  TimerEntry entry;
  entry.handle = next_handle_++;
  entry.remaining = std::max(0.0f, delay_seconds);
  entry.interval = 0.0f;
  entry.repeating = false;
  entry.callback = std::move(callback);

  const TimerHandle handle = entry.handle;
  if (updating_) {
    pending_add_.push_back(std::move(entry));
  } else {
    timers_.push_back(std::move(entry));
  }
  return handle;
}

TimerHandle TimerManager::Every(float interval_seconds, std::function<void()> callback) {
  if (!callback || !std::isfinite(interval_seconds) || interval_seconds <= 0.0f) {
    return kInvalidTimer;
  }
  TimerEntry entry;
  entry.handle = next_handle_++;
  entry.remaining = interval_seconds;
  entry.interval = interval_seconds;
  entry.repeating = true;
  entry.callback = std::move(callback);

  const TimerHandle handle = entry.handle;
  if (updating_) {
    pending_add_.push_back(std::move(entry));
  } else {
    timers_.push_back(std::move(entry));
  }
  return handle;
}

bool TimerManager::Cancel(TimerHandle handle) {
  if (handle == kInvalidTimer) {
    return false;
  }
  for (auto& entry : timers_) {
    if (entry.handle == handle && !entry.cancelled) {
      entry.cancelled = true;
      return true;
    }
  }
  for (auto& entry : pending_add_) {
    if (entry.handle == handle && !entry.cancelled) {
      entry.cancelled = true;
      return true;
    }
  }
  return false;
}

bool TimerManager::IsActive(TimerHandle handle) const {
  if (handle == kInvalidTimer) {
    return false;
  }
  for (const auto& entry : timers_) {
    if (entry.handle == handle && !entry.cancelled) {
      return true;
    }
  }
  for (const auto& entry : pending_add_) {
    if (entry.handle == handle && !entry.cancelled) {
      return true;
    }
  }
  return false;
}

void TimerManager::Update(float dt) {
  if (!std::isfinite(dt) || dt < 0.0f) {
    return;
  }

  updating_ = true;
  cleared_during_update_ = false;

  const std::size_t initial_count = timers_.size();
  for (std::size_t i = 0; i < initial_count; ++i) {
    if (cleared_during_update_ || i >= timers_.size()) {
      break;
    }
    if (timers_[i].cancelled) {
      continue;
    }

    timers_[i].remaining -= dt;
    if (!timers_[i].repeating) {
      if (timers_[i].remaining <= 0.0f) {
        timers_[i].cancelled = true;
        auto cb = std::move(timers_[i].callback);
        if (cb) {
          cb();
        }
      }
      continue;
    }

    int fires = 0;
    while (!cleared_during_update_ && i < timers_.size() && !timers_[i].cancelled &&
           timers_[i].remaining <= 0.0f && fires < kMaxRepeatFiresPerUpdate) {
      timers_[i].remaining += timers_[i].interval;
      auto cb = timers_[i].callback;
      if (cb) {
        cb();
      }
      ++fires;
    }
    if (!cleared_during_update_ && i < timers_.size() && fires >= kMaxRepeatFiresPerUpdate &&
        timers_[i].remaining <= 0.0f) {
      timers_[i].remaining = timers_[i].interval;
    }
  }

  updating_ = false;

  if (cleared_during_update_) {
    timers_.clear();
    pending_add_.clear();
    cleared_during_update_ = false;
    return;
  }

  timers_.erase(std::remove_if(timers_.begin(), timers_.end(),
                               [](const TimerEntry& entry) { return entry.cancelled; }),
                timers_.end());

  for (auto& pending : pending_add_) {
    if (!pending.cancelled) {
      timers_.push_back(std::move(pending));
    }
  }
  pending_add_.clear();
}

void TimerManager::Clear() {
  if (updating_) {
    cleared_during_update_ = true;
    for (auto& entry : timers_) {
      entry.cancelled = true;
    }
    pending_add_.clear();
    return;
  }
  timers_.clear();
  pending_add_.clear();
}

std::size_t TimerManager::GetActiveCount() const {
  std::size_t count = 0;
  for (const auto& entry : timers_) {
    if (!entry.cancelled) {
      ++count;
    }
  }
  for (const auto& entry : pending_add_) {
    if (!entry.cancelled) {
      ++count;
    }
  }
  return count;
}

}  // namespace engine::core
