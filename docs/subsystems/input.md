# Input Subsystem

The **Input** subsystem provides a polling-based interface for querying keyboard, mouse, and GLFW gamepad states, along with logical **Input Action Mapping** (`INP-02`) featuring per-frame edge detection (`Pressed`, `JustPressed`, `JustReleased`) and deterministic key simulation hooks for headless unit tests. Built on the platform window abstraction, it isolates downstream game logic from raw GLFW or platform-specific event callbacks.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/input/`
* **Internal Source**: `src/engine/input/`
* **Tests**: `tests/input_test.cpp`

---

## 1. Design & Architecture

```text
┌────────────────────────────────────────────────────────┐
│                   Downstream Game                      │
│   Input::IsKeyPressed(KeyCode::Space)                  │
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

When a `Window` is created (such as `GlfwWindow`), it automatically registers itself as the active target for `Input`. If no window is active or the engine is running in a headless environment, `Input` methods return safe fallback defaults (`false` or zero vectors) without crashing.

---

## 2. Public API Surface

Public headers live under `include/engine/input/`:

| Header | Type | Description |
| :--- | :--- | :--- |
| `input.h` | `Input`, `GamepadButton`, `GamepadAxis` | Static interface for keyboard, mouse, gamepad polling, logical input action mapping, and test simulation overrides. |
| `key_codes.h` | `KeyCode` | Enum class mapping standard keyboard keys (`Space`, `A`–`Z`, `D0`–`D9`, arrows, modifiers, function keys). |
| `mouse_button_codes.h`| `MouseButton` | Enum class mapping mouse buttons (`Left`, `Right`, `Middle`, `Button0`–`Button7`). |

### A. Input Action Mapping (`INP-02`)

Bind logical gameplay actions (e.g. `"jump"`, `"boost"`) to multiple keys and/or gamepad buttons, then query held and edge-transition states each frame:

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Update` | `static void Update()` | Advances per-frame edge tracking for all bound actions. Call once per frame after polling window events. |
| `BindAction` | `static void BindAction(const std::string& action, const std::vector<KeyCode>& keys)` | Binds a logical action name to one or more keyboard keys. |
| `BindActionGamepad` | `static void BindActionGamepad(const std::string& action, GamepadButton button, int gamepad_id = 0)` | Associates a gamepad button on `gamepad_id` with a logical action name. |
| `ClearActions` | `static void ClearActions()` | Clears all bound actions and edge-tracking history. |
| `IsActionPressed` | `static bool IsActionPressed(const std::string& action)` | Returns `true` while any key or gamepad binding for `action` is held down. |
| `IsActionJustPressed` | `static bool IsActionJustPressed(const std::string& action)` | Returns `true` only on the frame `action` transitions up $\rightarrow$ down. |
| `IsActionJustReleased` | `static bool IsActionJustReleased(const std::string& action)` | Returns `true` only on the frame `action` transitions down $\rightarrow$ up. |

### B. Gamepad Polling (GLFW)

Standard enums in `engine::input` match `GLFW_GAMEPAD_BUTTON_*` and `GLFW_GAMEPAD_AXIS_*` indices:
- **`GamepadButton`**: `A`, `B`, `X`, `Y`, `LeftBumper`, `RightBumper`, `Back`, `Start`, `Guide`, `LeftThumb`, `RightThumb`, `DpadUp`, `DpadRight`, `DpadDown`, `DpadLeft`.
- **`GamepadAxis`**: `LeftX`, `LeftY`, `RightX`, `RightY`, `LeftTrigger`, `RightTrigger`.

| Method | Signature | Description |
| :--- | :--- | :--- |
| `IsGamepadConnected` | `static bool IsGamepadConnected(int gamepad_id = 0)` | Returns `true` if a standard gamepad is connected at `gamepad_id` (`0..15`). |
| `IsGamepadButtonPressed` | `static bool IsGamepadButtonPressed(GamepadButton button, int gamepad_id = 0)` | Checks if a gamepad button is currently pressed. |
| `GetGamepadAxis` | `static float GetGamepadAxis(GamepadAxis axis, int gamepad_id = 0, float deadzone = 0.15f)` | Reads an analog axis in `[-1, 1]` with radial/threshold deadzone filtering. |

### C. Deterministic Test Overrides

| Method | Signature | Description |
| :--- | :--- | :--- |
| `SetSimulatedKeyState` | `static void SetSimulatedKeyState(KeyCode key, bool pressed)` | Overrides a key state for deterministic headless unit tests without a window. |
| `ClearSimulatedKeyStates` | `static void ClearSimulatedKeyStates()` | Clears all simulated key state overrides. |
| `PushChar` | `static void PushChar(char c)` | Appends a typed ASCII character (or `'\b'` for backspace) to the per-frame text input queue. Wired automatically to `glfwSetCharCallback` / `glfwSetKeyCallback` in `GlfwWindow` and callable directly in headless UI tests. |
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

// Setup bindings once
Input::ClearActions();
Input::BindAction("jump", {KeyCode::Space, KeyCode::W});
Input::BindActionGamepad("jump", GamepadButton::A);

// Inside the frame loop, after window->OnUpdate() / event polling:
Input::Update();

if (Input::IsActionJustPressed("jump")) {
  // Trigger jump impulse on rising edge only
}
if (Input::IsGamepadConnected(0)) {
  float move_x = Input::GetGamepadAxis(GamepadAxis::LeftX, 0, 0.15f);
  (void)move_x;
}
```

### Polling Mouse Position & Buttons
```cpp
using engine::input::Input;
using engine::input::MouseButton;

if (Input::IsMouseButtonPressed(MouseButton::Left)) {
  engine::math::Vector2 mouse = Input::GetMousePosition();
  // Fire projectile or place block at mouse position
}
```

---

## 4. Demo Validation

Run the Milestone 11 demo (`demos/m11_demo/main.cpp`) showcasing action mapping, gamepad bindings, and Lua action hooks:
```bash
make m11-demo
./build/demos/m11_demo --frames 10
```
