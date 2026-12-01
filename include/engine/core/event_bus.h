#ifndef ENGINE_CORE_EVENT_BUS_H_
#define ENGINE_CORE_EVENT_BUS_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::core {

/**
 * @brief Lightweight publish/subscribe EventBus for decoupled C++ and Lua
 * messaging.
 */
class EventBus {
 public:
  using Callback = std::function<void(const std::string& payload)>;
  using ListenerId = std::uint64_t;

  /**
   * @brief Returns the process-wide global EventBus instance.
   */
  static EventBus& Global() {
    static EventBus instance;
    return instance;
  }

  /**
   * @brief Subscribes a callback to the named event.
   * @return Unique listener handle that can be passed to Unsubscribe().
   */
  ListenerId Subscribe(const std::string& event_name, Callback callback) {
    const ListenerId id = next_id_++;
    listeners_[event_name].push_back({id, std::move(callback)});
    return id;
  }

  /**
   * @brief Removes a previously registered listener.
   */
  void Unsubscribe(const std::string& event_name, ListenerId id) {
    auto it = listeners_.find(event_name);
    if (it == listeners_.end()) {
      return;
    }
    auto& vec = it->second;
    vec.erase(
        std::remove_if(vec.begin(), vec.end(),
                       [id](const Entry& entry) { return entry.id == id; }),
        vec.end());
    if (vec.empty()) {
      listeners_.erase(it);
    }
  }

  /**
   * @brief Emits an event to all current subscribers.
   * Copies the subscriber list before dispatch so callbacks may safely
   * subscribe or unsubscribe during Emit().
   */
  void Emit(const std::string& event_name, const std::string& payload = "") {
    auto it = listeners_.find(event_name);
    if (it == listeners_.end()) {
      return;
    }
    const auto snapshot = it->second;
    for (const auto& entry : snapshot) {
      if (entry.callback) {
        entry.callback(payload);
      }
    }
  }

  /**
   * @brief Removes all subscribers across all events.
   */
  void Clear() { listeners_.clear(); }

  /**
   * @brief Returns the number of active listeners for the named event.
   */
  std::size_t ListenerCount(const std::string& event_name) const {
    auto it = listeners_.find(event_name);
    if (it == listeners_.end()) {
      return 0;
    }
    return it->second.size();
  }

 private:
  struct Entry {
    ListenerId id = 0;
    Callback callback;
  };

  std::unordered_map<std::string, std::vector<Entry>> listeners_;
  ListenerId next_id_ = 1;
};

}  // namespace engine::core

#endif  // ENGINE_CORE_EVENT_BUS_H_
