#include "engine/input/input.h"

#include "engine/platform/window.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#if defined(ENGINE_ENABLE_GLFW)
#include <GLFW/glfw3.h>
#endif

namespace engine::input {

namespace {

struct GamepadBinding {
  GamepadButton button = GamepadButton::A;
  int gamepad_id = 0;
};

struct ActionState {
  std::vector<KeyCode> keys;
  std::vector<GamepadBinding> gamepad_buttons;
  bool previous = false;
  bool current = false;
};

engine::platform::Window* g_target_window = nullptr;
std::unordered_map<std::string, ActionState> g_actions;
std::unordered_map<int, bool> g_simulated_keys;
std::string g_typed_chars;
bool g_has_last_cursor_pos = false;
double g_last_cursor_x = 0.0;
double g_last_cursor_y = 0.0;
engine::math::Vector2 g_pending_mouse_delta{0.0f, 0.0f};
engine::math::Vector2 g_frame_mouse_delta{0.0f, 0.0f};

bool EvaluateActionRaw(const ActionState& state) {
  for (KeyCode key : state.keys) {
    if (Input::IsKeyPressed(key)) {
      return true;
    }
  }
  for (const auto& binding : state.gamepad_buttons) {
    if (Input::IsGamepadButtonPressed(binding.button, binding.gamepad_id)) {
      return true;
    }
  }
  return false;
}

}  // namespace

void Input::SetTargetWindow(engine::platform::Window* window) {
  g_target_window = window;
  ResetMouseDeltaTracking();
}

engine::platform::Window* Input::GetTargetWindow() {
  return g_target_window;
}

void Input::Update() {
  g_frame_mouse_delta = g_pending_mouse_delta;
  g_pending_mouse_delta = engine::math::Vector2(0.0f, 0.0f);
  for (auto& [name, state] : g_actions) {
    state.previous = state.current;
    state.current = EvaluateActionRaw(state);
  }
}

bool Input::IsKeyPressed(KeyCode key) {
  auto sim_it = g_simulated_keys.find(static_cast<int>(key));
  if (sim_it != g_simulated_keys.end()) {
    return sim_it->second;
  }
#if defined(ENGINE_ENABLE_GLFW)
  if (!g_target_window) {
    return false;
  }
  auto* glfw_window = static_cast<GLFWwindow*>(g_target_window->GetNativeWindow());
  if (!glfw_window) {
    return false;
  }
  int state = glfwGetKey(glfw_window, static_cast<int>(key));
  return state == GLFW_PRESS || state == GLFW_REPEAT;
#else
  (void)key;
  return false;
#endif
}

bool Input::IsMouseButtonPressed(MouseButton button) {
#if defined(ENGINE_ENABLE_GLFW)
  if (!g_target_window) {
    return false;
  }
  auto* glfw_window = static_cast<GLFWwindow*>(g_target_window->GetNativeWindow());
  if (!glfw_window) {
    return false;
  }
  int state = glfwGetMouseButton(glfw_window, static_cast<int>(button));
  return state == GLFW_PRESS;
#else
  (void)button;
  return false;
#endif
}

engine::math::Vector2 Input::GetMousePosition() {
#if defined(ENGINE_ENABLE_GLFW)
  if (!g_target_window) {
    return engine::math::Vector2(0.0f, 0.0f);
  }
  auto* glfw_window = static_cast<GLFWwindow*>(g_target_window->GetNativeWindow());
  if (!glfw_window) {
    return engine::math::Vector2(0.0f, 0.0f);
  }
  double xpos = 0.0;
  double ypos = 0.0;
  glfwGetCursorPos(glfw_window, &xpos, &ypos);
  return engine::math::Vector2(static_cast<float>(xpos), static_cast<float>(ypos));
#else
  return engine::math::Vector2(0.0f, 0.0f);
#endif
}

engine::math::Vector2 Input::GetMousePositionBottomLeft(float viewport_height) {
  const auto pos = GetMousePosition();
  return engine::math::Vector2(pos.x, viewport_height - pos.y);
}

float Input::GetMouseX() {
  return GetMousePosition().x;
}

float Input::GetMouseY() {
  return GetMousePosition().y;
}

void Input::SetMouseCaptured(bool captured) {
  if (g_target_window != nullptr) {
    g_target_window->SetMouseCaptured(captured);
  } else {
    ResetMouseDeltaTracking();
  }
}

bool Input::IsMouseCaptured() {
  return g_target_window != nullptr && g_target_window->IsMouseCaptured();
}

engine::math::Vector2 Input::GetMouseDelta() {
  return g_frame_mouse_delta;
}

void Input::OnCursorPosition(double x, double y) {
  if (!g_has_last_cursor_pos) {
    g_last_cursor_x = x;
    g_last_cursor_y = y;
    g_has_last_cursor_pos = true;
    return;
  }
  g_pending_mouse_delta.x += static_cast<float>(x - g_last_cursor_x);
  g_pending_mouse_delta.y += static_cast<float>(y - g_last_cursor_y);
  g_last_cursor_x = x;
  g_last_cursor_y = y;
}

void Input::ResetMouseDeltaTracking() {
  g_has_last_cursor_pos = false;
  g_last_cursor_x = 0.0;
  g_last_cursor_y = 0.0;
  g_pending_mouse_delta = engine::math::Vector2(0.0f, 0.0f);
  g_frame_mouse_delta = engine::math::Vector2(0.0f, 0.0f);
}

void Input::BindAction(const std::string& action, const std::vector<KeyCode>& keys) {
  g_actions[action].keys = keys;
}

void Input::BindActionGamepad(const std::string& action, GamepadButton button, int gamepad_id) {
  g_actions[action].gamepad_buttons.push_back({button, gamepad_id});
}

void Input::ClearActions() {
  g_actions.clear();
}

bool Input::IsActionPressed(const std::string& action) {
  auto it = g_actions.find(action);
  if (it == g_actions.end()) {
    return false;
  }
  return it->second.current;
}

bool Input::IsActionJustPressed(const std::string& action) {
  auto it = g_actions.find(action);
  if (it == g_actions.end()) {
    return false;
  }
  return it->second.current && !it->second.previous;
}

bool Input::IsActionJustReleased(const std::string& action) {
  auto it = g_actions.find(action);
  if (it == g_actions.end()) {
    return false;
  }
  return !it->second.current && it->second.previous;
}

bool Input::IsGamepadConnected(int gamepad_id) {
#if defined(ENGINE_ENABLE_GLFW)
  if (gamepad_id < GLFW_JOYSTICK_1 || gamepad_id > GLFW_JOYSTICK_LAST) {
    return false;
  }
  return glfwJoystickIsGamepad(gamepad_id) == GLFW_TRUE;
#else
  (void)gamepad_id;
  return false;
#endif
}

bool Input::IsGamepadButtonPressed(GamepadButton button, int gamepad_id) {
#if defined(ENGINE_ENABLE_GLFW)
  if (!IsGamepadConnected(gamepad_id)) {
    return false;
  }
  GLFWgamepadstate state;
  if (glfwGetGamepadState(gamepad_id, &state) != GLFW_TRUE) {
    return false;
  }
  const int idx = static_cast<int>(button);
  if (idx < 0 || idx > GLFW_GAMEPAD_BUTTON_LAST) {
    return false;
  }
  return state.buttons[idx] == GLFW_PRESS;
#else
  (void)button;
  (void)gamepad_id;
  return false;
#endif
}

float Input::GetGamepadAxis(GamepadAxis axis, int gamepad_id, float deadzone) {
#if defined(ENGINE_ENABLE_GLFW)
  if (!IsGamepadConnected(gamepad_id)) {
    return 0.0f;
  }
  GLFWgamepadstate state;
  if (glfwGetGamepadState(gamepad_id, &state) != GLFW_TRUE) {
    return 0.0f;
  }
  const int idx = static_cast<int>(axis);
  if (idx < 0 || idx > GLFW_GAMEPAD_AXIS_LAST) {
    return 0.0f;
  }
  const float value = state.axes[idx];
  return std::fabs(value) < deadzone ? 0.0f : value;
#else
  (void)axis;
  (void)gamepad_id;
  (void)deadzone;
  return 0.0f;
#endif
}

void Input::SetSimulatedKeyState(KeyCode key, bool pressed) {
  g_simulated_keys[static_cast<int>(key)] = pressed;
}

void Input::ClearSimulatedKeyStates() {
  g_simulated_keys.clear();
}

void Input::PushChar(char c) {
  g_typed_chars.push_back(c);
}

std::string Input::ConsumeTypedChars() {
  std::string out;
  out.swap(g_typed_chars);
  return out;
}

engine::math::Vector2 Input::RemapMouseToVirtualBottomLeft(
    const engine::math::Vector2& raw_mouse_top_left, float window_height, float vp_x, float vp_y,
    float vp_w, float vp_h, float virtual_w, float virtual_h, bool clamp) {
  const float bl_x = raw_mouse_top_left.x;
  const float bl_y = window_height - raw_mouse_top_left.y;
  if (vp_w <= 0.0f || vp_h <= 0.0f || virtual_w <= 0.0f || virtual_h <= 0.0f) {
    return {bl_x, bl_y};
  }
  float nx = (bl_x - vp_x) / vp_w;
  float ny = (bl_y - vp_y) / vp_h;
  if (clamp) {
    nx = std::clamp(nx, 0.0f, 1.0f);
    ny = std::clamp(ny, 0.0f, 1.0f);
  }
  return {nx * virtual_w, ny * virtual_h};
}

void Input::Reset() {
  g_target_window = nullptr;
  g_actions.clear();
  g_simulated_keys.clear();
  g_typed_chars.clear();
  ResetMouseDeltaTracking();
}

}  // namespace engine::input
