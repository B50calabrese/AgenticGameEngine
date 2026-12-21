#ifndef ENGINE_DEBUG_DEV_CONSOLE_H_
#define ENGINE_DEBUG_DEV_CONSOLE_H_

#include "engine/renderer/draw2d/font.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::debug {

/**
 * @brief In-engine Developer Console / Command Bar for runtime commands.
 */
class DevConsole {
 public:
  using CommandFn = std::function<std::string(const std::vector<std::string>&)>;

  DevConsole();

  void RegisterCommand(const std::string& name, const std::string& description, CommandFn fn);
  bool Execute(const std::string& command_line);

  void Toggle() {
    is_open_ = !is_open_;
  }
  void SetOpen(bool open) {
    is_open_ = open;
  }
  bool IsOpen() const {
    return is_open_;
  }

  void Update();

  void SetInputBuffer(const std::string& text) {
    input_buffer_ = text;
  }
  const std::string& GetInputBuffer() const {
    return input_buffer_;
  }
  const std::vector<std::string>& GetOutputLog() const {
    return output_log_;
  }
  void ClearLog() {
    output_log_.clear();
  }

  void Render(float viewport_width, float viewport_height,
              const std::shared_ptr<engine::renderer::draw2d::Font>& font) const;

 private:
  struct CommandEntry {
    std::string description;
    CommandFn fn;
  };

  std::unordered_map<std::string, CommandEntry> commands_;
  std::vector<std::string> output_log_;
  std::string input_buffer_;
  bool is_open_ = false;
  bool prev_keys_[512] = {};
};

}  // namespace engine::debug

#endif  // ENGINE_DEBUG_DEV_CONSOLE_H_
