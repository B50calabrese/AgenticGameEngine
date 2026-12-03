# ADR 0014: Responsive UI Widgets, Physics Layers & Spatial Queries, and Camera2D

* **Status**: Accepted
* **Date**: 2026-12-02
* **Deciders**: Systems Architect, Lead Developer, User

## Context and Problem Statement

To move from prototype demos to production indie 2D games, three ergonomics gaps remained after Milestone 12:
1. **UI (`UI-02`)**: Hardcoded pixel coordinates break on window resize, borders distort without 9-Slice scaling, and games need `ProgressBar`, `Slider`, `Toggle`, `TextInput`, and keyboard/gamepad focus navigation out of the box.
2. **Physics (`PHYS-02`)**: All colliders interacted indiscriminately with no layer/mask filtering, triggers lacked stateful enter/exit events, and gameplay code had no `Raycast2D` or `OverlapCircle` spatial queries.
3. **Camera (`REND-09`)**: Every game had to manually assemble orthographic matrices, follow logic, bounds clamping, and screen shake offsets.

## Decision Outcome

1. **Anchored UI & Widgets (`include/engine/ui/rect.h`, `ui_context.h`)**:
   - Added `Anchor` presets and `AnchorRect(parent, anchor, size, offset, pad)` for resolution-independent layouts.
   - Added `NineSlicePanel`, `ProgressBar`, `Slider`, `Toggle`, `TextInput` (backed by `Input::PushChar` / `ConsumeTypedChars` wired to `glfwSetCharCallback`), and `FocusNext` / `FocusPrev` / `ActivateFocused` navigation.
2. **Layer-Filtered Physics & Queries (`include/engine/physics/physics_2d.h`)**:
   - Extended `BoxCollider2DComponent` with `layer` (`0x1u`) and `mask` (`0xFFFFFFFFu`) bitmasks (backward compatible).
   - Added per-`Registry` contact diffing in `StepPhysics2D`, emitting entity-scoped `"collision_enter"`, `"collision_exit"`, `"trigger_enter"`, and `"trigger_exit"` events via `Registry::Events()`.
   - Added slab-based `Raycast2D`, `OverlapCircle`, and `OverlapBox`, plus Lua bindings `engine.raycast` and `engine.overlap_circle`.
3. **First-Class `Camera2D` (`include/engine/renderer/camera_2d.h`)**:
   - Implemented `Camera2DComponent` and `Camera2DSystem` with damped deadzone follow, world bounds clamping, zoom, quadratic trauma screen shake, `GetViewProjection()`, and `ScreenToWorld()` / `WorldToScreen()`.
4. **Verification**: Validated by 5 new unit tests in `tests/m13_test.cpp` (84/84 total passing) and interactive `make m13-demo`.
