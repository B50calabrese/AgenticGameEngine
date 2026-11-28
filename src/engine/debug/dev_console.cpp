#include "engine/debug/dev_console.h"

#include <algorithm>
#include <sstream>

#include "engine/input/input.h"
#include "engine/input/key_codes.h"
#include "engine/renderer/color.h"
#include "engine/renderer/primitive_renderer.h"

namespace engine::debug {

DevConsole::DevConsole() {
  RegisterCommand("help", "List all registered commands",
                  [this](const std::vector<std::string>&) {
                    std::string out = "Commands: ";
                    bool first = true;
                    for (const auto& [name, entry] : commands_) {
                      if (!first) {
                        out += ", ";
                      }
                      out += name;
                      first = false;
                    }
                    return out;
                  });
  RegisterCommand("clear", "Clear console output",
                  [this](const std::vector<std::string>&) {
                    ClearLog();
                    return std::string("");
                  });
}

void DevConsole::RegisterCommand(const std::string& name,
                                 const std::string& description,
                                 CommandFn fn) {
  commands_[name] = {description, std::move(fn)};
}

bool DevConsole::Execute(const std::string& command_line) {
  std::istringstream iss(command_line);
  std::string cmd;
  if (!(iss >> cmd)) {
    return false;
  }

  std::vector<std::string> args;
  std::string arg;
  while (iss >> arg) {
    args.push_back(arg);
  }

  output_log_.push_back("> " + command_line);
  auto it = commands_.find(cmd);
  if (it == commands_.end()) {
    output_log_.push_back("Unknown command: " + cmd);
    return false;
  }

  const std::string result = it->second.fn(args);
  if (!result.empty()) {
    output_log_.push_back(result);
  }
  return true;
}

void DevConsole::Update() {
  auto key_just_pressed = [&](engine::input::KeyCode k) {
    const int idx = static_cast<int>(k);
    const bool down = engine::input::Input::IsKeyPressed(k);
    const bool just = down && !prev_keys_[idx];
    prev_keys_[idx] = down;
    return just;
  };

  if (key_just_pressed(engine::input::KeyCode::GraveAccent)) {
    Toggle();
  }
  if (!is_open_) {
    return;
  }

  const bool shift =
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::LeftShift) ||
      engine::input::Input::IsKeyPressed(engine::input::KeyCode::RightShift);

  for (int k = static_cast<int>(engine::input::KeyCode::A);
       k <= static_cast<int>(engine::input::KeyCode::Z); ++k) {
    if (key_just_pressed(static_cast<engine::input::KeyCode>(k))) {
      input_buffer_ += static_cast<char>(
          (shift ? 'A' : 'a') +
          (k - static_cast<int>(engine::input::KeyCode::A)));
    }
  }
  for (int k = static_cast<int>(engine::input::KeyCode::D0);
       k <= static_cast<int>(engine::input::KeyCode::D9); ++k) {
    if (key_just_pressed(static_cast<engine::input::KeyCode>(k))) {
      input_buffer_ += static_cast<char>(
          '0' + (k - static_cast<int>(engine::input::KeyCode::D0)));
    }
  }
  if (key_just_pressed(engine::input::KeyCode::Minus)) {
    input_buffer_ += shift ? '_' : '-';
  }
  if (key_just_pressed(engine::input::KeyCode::Space)) {
    input_buffer_ += ' ';
  }
  if (key_just_pressed(engine::input::KeyCode::Backspace) &&
      !input_buffer_.empty()) {
    input_buffer_.pop_back();
  }
  if (key_just_pressed(engine::input::KeyCode::Enter) &&
      !input_buffer_.empty()) {
    Execute(input_buffer_);
    input_buffer_.clear();
  }
}

void DevConsole::Render(
    float viewport_width, float viewport_height,
    const std::shared_ptr<engine::renderer::Font>& font) const {
  if (!is_open_) {
    return;
  }

  const float bar_height = 180.0f;
  const float y = viewport_height - bar_height;
  engine::renderer::PrimitiveRenderer::DrawQuad(
      0.0f, y, viewport_width, bar_height,
      engine::renderer::Color(0.05f, 0.06f, 0.09f, 0.90f));
  engine::renderer::PrimitiveRenderer::DrawRectOutline(
      0.0f, y, viewport_width, bar_height,
      engine::renderer::Color(0.35f, 0.55f, 0.85f, 1.0f), 1.5f);

  if (font) {
    const std::size_t max_lines = 5;
    const std::size_t start =
        output_log_.size() > max_lines ? output_log_.size() - max_lines : 0;
    float line_y = viewport_height - 30.0f;
    for (std::size_t i = start; i < output_log_.size(); ++i) {
      font->DrawString(output_log_[i], {16.0f, line_y},
                       engine::renderer::Color::White());
      line_y -= 26.0f;
    }
    font->DrawString("> " + input_buffer_ + "_", {16.0f, y + 14.0f},
                     engine::renderer::Color::Cyan());
  }
}

}  // namespace engine::debug
