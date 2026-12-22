#ifndef ENGINE_INPUT_INPUT_H_
#define ENGINE_INPUT_INPUT_H_

#include "engine/input/key_codes.h"
#include "engine/input/mouse_button_codes.h"
#include "engine/math/vector2.h"

#include <string>
#include <vector>

namespace engine::platform {
class Window;
}  // namespace engine::platform

namespace engine::input {

/**
 * @brief Standard gamepad button indices matching GLFW_GAMEPAD_BUTTON_*.
 */
enum class GamepadButton : int {
  A = 0,
  B = 1,
  X = 2,
  Y = 3,
  LeftBumper = 4,
  RightBumper = 5,
  Back = 6,
  Start = 7,
  Guide = 8,
  LeftThumb = 9,
  RightThumb = 10,
  DpadUp = 11,
  DpadRight = 12,
  DpadDown = 13,
  DpadLeft = 14
};

/**
 * @brief Standard gamepad axis indices matching GLFW_GAMEPAD_AXIS_*.
 */
enum class GamepadAxis : int {
  LeftX = 0,
  LeftY = 1,
  RightX = 2,
  RightY = 3,
  LeftTrigger = 4,
  RightTrigger = 5
};

/**
 * @brief Polling-based input interface for keyboard, mouse, gamepad, and
 * logical input action mapping with per-frame edge detection.
 */
class Input {
 public:
  /**
   * @brief Associates the input system with an active platform window.
   */
  static void SetTargetWindow(engine::platform::Window* window);

  /**
   * @brief Retrieves the currently targeted window, if any.
   */
  static engine::platform::Window* GetTargetWindow();

  /**
   * @brief Advances per-frame edge tracking for all bound input actions.
   * Call once per frame after polling window events.
   */
  static void Update();

  /**
   * @brief Checks if a specific keyboard key is currently held down.
   */
  static bool IsKeyPressed(KeyCode key);

  /**
   * @brief Checks if a specific mouse button is currently held down.
   */
  static bool IsMouseButtonPressed(MouseButton button);

  /**
   * @brief Returns current mouse cursor position in window coordinates (pixels).
   */
  static engine::math::Vector2 GetMousePosition();

  /**
   * @brief Returns mouse cursor position converted to bottom-left origin
   * (`{pos.x, viewport_height - pos.y}`).
   */
  static engine::math::Vector2 GetMousePositionBottomLeft(float viewport_height);

  /**
   * @brief Remaps a raw top-left window mouse coordinate into bottom-left virtual
   * coordinates inside a letterboxed/scaled viewport `(vp_x, vp_y, vp_w, vp_h)`.
   */
  static engine::math::Vector2 RemapMouseToVirtualBottomLeft(
      const engine::math::Vector2& raw_mouse_top_left, float window_height, float vp_x, float vp_y,
      float vp_w, float vp_h, float virtual_w, float virtual_h, bool clamp = true);

  static float GetMouseX();
  static float GetMouseY();

  /**
   * @brief Enables or disables FPS-style cursor capture on the target window.
   * Suppresses cursor jump spikes on toggle.
   */
  static void SetMouseCaptured(bool captured);

  /**
   * @brief Returns true if cursor capture is active on the target window.
   */
  static bool IsMouseCaptured();

  /**
   * @brief Returns the accumulated relative mouse delta latched on the most recent
   * Input::Update() call.
   */
  static engine::math::Vector2 GetMouseDelta();

  /**
   * @brief Records a raw cursor position event for relative delta accumulation.
   * Called by platform window callbacks or deterministic unit tests.
   */
  static void OnCursorPosition(double x, double y);

  /**
   * @brief Resets relative mouse delta anchor and clears pending/frame deltas.
   */
  static void ResetMouseDeltaTracking();

  /**
   * @brief Binds a logical action name (e.g. "jump") to one or more keys.
   */
  static void BindAction(const std::string& action, const std::vector<KeyCode>& keys);

  /**
   * @brief Associates a gamepad button with a logical action name.
   */
  static void BindActionGamepad(const std::string& action, GamepadButton button,
                                int gamepad_id = 0);

  /**
   * @brief Clears all bound actions and edge-tracking history.
   */
  static void ClearActions();

  /**
   * @brief Returns true while any binding for the action is held down.
   */
  static bool IsActionPressed(const std::string& action);

  /**
   * @brief Returns true only on the frame the action transitions up -> down.
   */
  static bool IsActionJustPressed(const std::string& action);

  /**
   * @brief Returns true only on the frame the action transitions down -> up.
   */
  static bool IsActionJustReleased(const std::string& action);

  /**
   * @brief Returns true if a standard gamepad is connected at gamepad_id (0..15).
   */
  static bool IsGamepadConnected(int gamepad_id = 0);

  /**
   * @brief Checks if a gamepad button is currently pressed.
   */
  static bool IsGamepadButtonPressed(GamepadButton button, int gamepad_id = 0);

  /**
   * @brief Reads a gamepad analog axis in [-1, 1] with deadzone filtering.
   */
  static float GetGamepadAxis(GamepadAxis axis, int gamepad_id = 0, float deadzone = 0.15f);

  /**
   * @brief Overrides a key state for deterministic headless unit tests.
   */
  static void SetSimulatedKeyState(KeyCode key, bool pressed);

  /**
   * @brief Clears all simulated key state overrides.
   */
  static void ClearSimulatedKeyStates();

  /**
   * @brief Appends a typed character (printable ASCII or '\b' for backspace) to
   * the per-frame text input queue. Called by GLFW callbacks or unit tests.
   */
  static void PushChar(char c);

  /**
   * @brief Returns and clears all queued characters typed since the last call.
   */
  static std::string ConsumeTypedChars();

  /**
   * @brief Resets all input facade state (window pointer, actions, simulated
   * keys, and typed character buffer).
   */
  static void Reset();
};

}  // namespace engine::input

#endif  // ENGINE_INPUT_INPUT_H_
