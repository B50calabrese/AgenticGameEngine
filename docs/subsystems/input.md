# Input Subsystem

The **Input** subsystem (`engine::input`) provides a polling-based interface for querying keyboard, mouse, and GLFW gamepad states, along with logical **Input Action Mapping** (`INP-02`) featuring per-frame edge detection (`Pressed`, `JustPressed`, `JustReleased`) and deterministic key simulation hooks for headless unit tests. Built on the platform window abstraction, it isolates downstream game logic from raw GLFW or platform-specific event callbacks.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/input/` (`input.h`, `key_codes.h`, `mouse_button_codes.h`)
* **Internal Source**: `src/engine/input/`
* **Tests**: `tests/input_test.cpp`

---

## 1. Design & Architecture

```text
┌────────────────────────────────────────────────────────┐
│                   Downstream Game                      │
│   Input::IsKeyPressed(KeyCode::Space)                  │
│   Input::GetMousePositionBottomLeft(viewport_height)   │
│   Input::IsActionJustPressed("jump")                   │
│   Input::GetGamepadAxis(GamepadAxis::LeftX)            │
└───────────────────────────┬────────────────────────────┘
                            │
┌───────────────────────────▼────────────────────────────┐
│                    Input Interface                     │
│               (engine::input::Input)                   │
└───────────────────────────┬────────────────────────────┘
                            │
┌───────────────────────────▼────────────────────────────┐
│            Active Platform Window / GLFW               │
│          (Window / GlfwWindow + GLFW Gamepad)          │
└────────────────────────────────────────────────────────┘
```

When a `Window` is created (such as `GlfwWindow`), it automatically registers itself as the active target for `Input`. When using `engine::app::Application`, `Input::Update()` is called automatically every frame. If no window is active or the engine is running in a headless environment, `Input` methods return safe fallback defaults (`false` or zero vectors) without crashing.

---

## 2. Public API Surface

Public headers live under `include/engine/input/`:

| Header | Type | Description |
| :--- | :--- | :--- |
| `input.h` | `Input`, `GamepadButton`, `GamepadAxis` | Static interface for keyboard, mouse, gamepad polling, logical input action mapping, text queue, and test simulation overrides. |
| `key_codes.h` | `KeyCode` | Enum class mapping standard keyboard keys (`Space`, `A`–`Z`, `D0`–`D9`, arrows, modifiers, function keys). |
| `mouse_button_codes.h` | `MouseButton` | Enum class mapping mouse buttons (`Left`, `Right`, `Middle`, `Button0`–`Button7`). |

### A. Keyboard & Mouse Polling

| Method | Signature | Description |
| :--- | :--- | :--- |
| `SetTargetWindow` | `static void SetTargetWindow(engine::platform::Window* window)` | Associates `Input` with an active platform window (called automatically by `Window::Create`). |
| `GetTargetWindow` | `static engine::platform::Window* GetTargetWindow()` | Retrieves the currently targeted window, or `nullptr`. |
| `IsKeyPressed` | `static bool IsKeyPressed(KeyCode key)` | Checks if a keyboard key is currently held down. |
| `IsMouseButtonPressed` | `static bool IsMouseButtonPressed(MouseButton button)` | Checks if a mouse button is currently held down. |
| `GetMousePosition` | `static engine::math::Vector2 GetMousePosition()` | Returns mouse cursor position in window pixel coordinates (top-left origin). |
| `GetMousePositionBottomLeft` | `static engine::math::Vector2 GetMousePositionBottomLeft(float viewport_height)` | Returns mouse cursor position converted to bottom-left origin (`{pos.x, viewport_height - pos.y}`), matching `UIContext`, `PrimitiveRenderer`, and `Camera2DSystem::ScreenToWorld`. |
| `GetMouseX` / `GetMouseY` | `static float GetMouseX()`, `static float GetMouseY()` | Convenience accessors for window cursor X and Y components. |
| `SetMouseCaptured` / `IsMouseCaptured` | `static void SetMouseCaptured(bool captured)`, `static bool IsMouseCaptured()` | Toggles FPS-style cursor capture on the target window and suppresses initial cursor-warp jump spikes. |
| `GetMouseDelta` | `static engine::math::Vector2 GetMouseDelta()` | Returns the accumulated relative mouse delta latched during the most recent `Input::Update()`. |
| `OnCursorPosition` / `ResetMouseDeltaTracking` | `static void OnCursorPosition(double x, double y)`, `static void ResetMouseDeltaTracking()` | Platform cursor callback hook and deterministic delta anchor reset (callable directly in headless unit tests). |

### B. Input Action Mapping (`INP-02`)

Bind logical gameplay actions (e.g. `"jump"`, `"boost"`) to multiple keys and/or gamepad buttons, then query held and edge-transition states each frame:

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Update` | `static void Update()` | Advances per-frame edge tracking for all bound actions. Call once per frame after polling window events (`Application::Run()` calls this automatically). |
| `BindAction` | `static void BindAction(const std::string& action, const std::vector<KeyCode>& keys)` | Binds a logical action name to one or more keyboard keys. |
| `BindActionGamepad` | `static void BindActionGamepad(const std::string& action, GamepadButton button, int gamepad_id = 0)` | Associates a gamepad button on `gamepad_id` with a logical action name. |
| `ClearActions` | `static void ClearActions()` | Clears all bound actions and edge-tracking history. |
| `IsActionPressed` | `static bool IsActionPressed(const std::string& action)` | Returns `true` while any key or gamepad binding for `action` is held down. |
| `IsActionJustPressed` | `static bool IsActionJustPressed(const std::string& action)` | Returns `true` only on the frame `action` transitions up $\rightarrow$ down. |
| `IsActionJustReleased` | `static bool IsActionJustReleased(const std::string& action)` | Returns `true` only on the frame `action` transitions down $\rightarrow$ up. |

### C. Gamepad Polling (GLFW)

Standard enums in `engine::input` match `GLFW_GAMEPAD_BUTTON_*` and `GLFW_GAMEPAD_AXIS_*` indices:
- **`GamepadButton`**: `A`, `B`, `X`, `Y`, `LeftBumper`, `RightBumper`, `Back`, `Start`, `Guide`, `LeftThumb`, `RightThumb`, `DpadUp`, `DpadRight`, `DpadDown`, `DpadLeft`.
- **`GamepadAxis`**: `LeftX`, `LeftY`, `RightX`, `RightY`, `LeftTrigger`, `RightTrigger`.

| Method | Signature | Description |
| :--- | :--- | :--- |
| `IsGamepadConnected` | `static bool IsGamepadConnected(int gamepad_id = 0)` | Returns `true` if a standard gamepad is connected at `gamepad_id` (`0..15`). |
| `IsGamepadButtonPressed` | `static bool IsGamepadButtonPressed(GamepadButton button, int gamepad_id = 0)` | Checks if a gamepad button is currently pressed. |
| `GetGamepadAxis` | `static float GetGamepadAxis(GamepadAxis axis, int gamepad_id = 0, float deadzone = 0.15f)` | Reads an analog axis in `[-1, 1]` with deadzone filtering. |

### D. Text Input & Deterministic Test Overrides

| Method | Signature | Description |
| :--- | :--- | :--- |
| `SetSimulatedKeyState` | `static void SetSimulatedKeyState(KeyCode key, bool pressed)` | Overrides a key state for deterministic headless unit tests without a window. |
| `ClearSimulatedKeyStates` | `static void ClearSimulatedKeyStates()` | Clears all simulated key state overrides. |
| `PushChar` | `static void PushChar(char c)` | Appends a typed ASCII character (or `'\b'` for backspace) to the per-frame text input queue. Wired automatically to `GlfwWindow` callbacks and callable directly in headless UI tests. |
| `ConsumeTypedChars` | `static std::string ConsumeTypedChars()` | Returns and clears all characters queued since the last call (consumed once per frame by `UIContext::BeginFrame`). |

Related Core Timing:
| Header | Type | Description |
| :--- | :--- | :--- |
| `timestep.h` | `Timestep` | Float wrapper representing frame delta time with `.GetSeconds()` and `.GetMilliseconds()`. |
| `clock.h` | `Clock` | Precision timer providing `Tick()` to calculate delta time and total elapsed running time. |

---

## 3. Usage Examples

### Polling Keyboard Input in Game Loop
```cpp
#include "engine/engine.h"

using engine::input::Input;
using engine::input::KeyCode;

void UpdatePlayer(engine::math::Vector2* position, float speed, engine::core::Timestep dt) {
  if (Input::IsKeyPressed(KeyCode::W) || Input::IsKeyPressed(KeyCode::Up)) {
    position->y += speed * dt;
  }
  if (Input::IsKeyPressed(KeyCode::S) || Input::IsKeyPressed(KeyCode::Down)) {
    position->y -= speed * dt;
  }
  if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left)) {
    position->x -= speed * dt;
  }
  if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) {
    position->x += speed * dt;
  }
}
```

### Input Action Mapping & Gamepad Polling
```cpp
using engine::input::GamepadAxis;
using engine::input::GamepadButton;
using engine::input::Input;
using engine::input::KeyCode;

// Setup bindings once (e.g. inside Application::OnInit)
Input::ClearActions();
Input::BindAction("jump", {KeyCode::Space, KeyCode::W});
Input::BindActionGamepad("jump", GamepadButton::A);

// Inside Application::OnUpdate (Input::Update() is already called before OnUpdate):
if (Input::IsActionJustPressed("jump")) {
  // Trigger jump impulse on rising edge only
}
if (Input::IsGamepadConnected(0)) {
  float move_x = Input::GetGamepadAxis(GamepadAxis::LeftX, 0, 0.15f);
  (void)move_x;
}
```

### Polling Bottom-Left Mouse Coordinates & Buttons
```cpp
using engine::input::Input;
using engine::input::MouseButton;

// Inside OnRender(width, height) or camera screen-to-world conversion:
if (Input::IsMouseButtonPressed(MouseButton::Left)) {
  const engine::math::Vector2 screen_mouse = Input::GetMousePositionBottomLeft(viewport_height);
  const engine::math::Vector2 world_mouse =
      engine::ecs::Camera2DSystem::ScreenToWorld(camera, screen_mouse);
  (void)world_mouse;
}
```

---

## 4. Demo Validation & Related ADRs

Run the tutorial and tech demos showcasing action mapping, gamepad bindings, and `GetMousePositionBottomLeft`:
```bash
make tut-01
./build/demos/tut_01_hello_app --frames 10

make tech-ui-physics
./build/demos/tech_ui_camera_physics --frames 10
```

## v0.2.0 Virtual Resolution & Reset

* **`Input::RemapMouseToVirtualBottomLeft(...)`**: Maps top-left raw window pixels into bottom-left virtual coordinates inside a letterboxed/scaled viewport.
* **`Input::Reset()`**: Deterministically clears target window pointer, bound actions, simulated keys, and typed character buffer.

* **Related ADRs**: [ADR 0006 - Polling Input & Timestep](../adr/0006-polling-input-and-frame-timestep.md), [ADR 0014 - Responsive UI, Physics Queries & Camera2D](../adr/0014-responsive-ui-physics-queries-and-camera2d.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
