# ADR 0012: Dual-Tier Immediate-Mode In-Game UI, Debug HUD & Editor Dear ImGui Isolation

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems Agent
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

**AgenticGameEngine** serves three distinct user-interface needs:
1. **In-Game Consumer UI (`engine::ui`)**: Menus, HUD panels, clickable/textured buttons, labels, and draggable cards/elements inside shipped 2D games consuming `engine::engine`.
2. **In-Engine Runtime Diagnostics (`engine::debug`)**: Toggleable developer command console (`~` / backtick) and real-time FPS / frame-time / draw-call telemetry overlay usable inside any demo or consumer game.
3. **Standalone Authoring Tooling (`demos/editor`)**: Dockable multi-panel scene hierarchy, component inspector, asset browser, and pixel-art editor.

Coupling `engine::engine` directly to Dear ImGui for in-game UI and debug overlays would bloat the core static library, require consumers to manage ImGui context/backend lifecycles, and risk leaking `imgui.h` into `include/engine/`.

## Considered Options

* **Option 1: Use Dear ImGui Everywhere (In-Game UI, Debug HUD, and Editor)**
  * *Pros*: Rich widget set with minimal custom UI code.
  * *Cons*: Couples `engine::engine` to ImGui + GLFW/OpenGL3 backends, styles look like developer tools rather than game UI, and violates submodule isolation if `imgui.h` surfaces in public headers.
* **Option 2: Heavyweight Retained-Mode Widget Tree inside `engine::ui`**
  * *Pros*: Persistent layout nodes and event/focus hierarchies.
  * *Cons*: High upfront complexity, heap-allocated widget trees, and boilerplate synchronization between game state and UI state for simple HUDs and card games.
* **Option 3: Vendor-Free Immediate-Mode `engine::ui` + `engine::debug` Built on `PrimitiveRenderer`/`Font`, with Dear ImGui (`imgui_docking`) Confined Strictly to `demos/editor`**
  * *Pros*: Zero third-party UI dependencies in `engine::engine` and `include/engine/`; headless-testable `UIContext` and `DevConsole`; full docking power of Dear ImGui available in the standalone editor executable without polluting downstream games.
  * *Cons*: Advanced in-game layout primitives (anchoring, 9-slice, sliders, text inputs — planned in `UI-02`) must be implemented incrementally in `engine::ui`.

## Decision Outcome

Chosen option: **Option 3 — Lightweight Engine-Native Immediate-Mode `UIContext` (`engine::ui`) and `DevConsole`/`StatsOverlay` (`engine::debug`), Keeping Dear ImGui Private to `demos/editor`**.

### Key Architectural Invariants

1. **Immediate-Mode `UIContext` & `Rect` (`include/engine/ui/rect.h`, `include/engine/ui/ui_context.h`, `src/engine/ui/ui_context.cpp`)**:
   * `Rect` provides bottom-left-origin axis-aligned `Contains(point)` and `Overlaps(other)` hit-testing.
   * `UIContext::BeginFrame(viewport_height)` polls `engine::input::Input` and flips top-left window mouse coordinates (`viewport_height - raw_pos.y`) into bottom-left UI space; an overloaded `BeginFrame(mouse_pos, mouse_down)` enables deterministic headless unit tests without a window or OpenGL context.
   * Widgets (`Panel`, `Label`, `Button` with `ButtonStyle` color states and optional `Texture2D`, plus `IsHovered` and `IsDragging` returning delta via `Vector2* out_delta`) track active interaction via `active_id_` and submit geometry directly through `PrimitiveRenderer` and `Font`.
2. **In-Engine `DevConsole` & `StatsOverlay` (`include/engine/debug/`, `src/engine/debug/`)**:
   * `DevConsole` maintains a string command registry (`RegisterCommand`, `Execute` with built-in `help` and `clear`), edge-detected keyboard input polling (`GraveAccent` toggle, alphanumeric/space/backspace/enter editing) in `Update()`, and translucent top-of-screen rendering via `PrimitiveRenderer` and `Font`.
   * `StatsOverlay` computes instantaneous `frame_time_ms_` and `fps_` in `Update(dt_seconds)` (guarding `dt_seconds <= 0.00001f`) and renders FPS, frame time, `draw_calls`, `quad_count`, and `line_count` from `PrimitiveRenderer::GetStats()`.
3. **Strict Dear ImGui Target Isolation (`CMakeLists.txt`, `demos/CMakeLists.txt`)**:
   * `imgui_docking` is linked **only** to the `editor` demo target (`target_link_libraries(editor PRIVATE engine::engine imgui_docking)`), never to `engine`. Public headers under `include/engine/` remain 100% free of `imgui.h`.

### Consequences

* **Positive**:
  * Submodule consumers get immediate-mode 2D game UI and runtime debug overlays out of `engine::engine` with zero ImGui dependency or header pollution.
  * Both `UIContext` and `DevConsole`/`StatsOverlay` are unit-testable headlessly without creating an OpenGL context.
  * The standalone `editor` executable still enjoys full Dear ImGui docking workflows.
* **Negative**:
  * `UIContext` currently uses explicit screen-space `Rect` coordinates; responsive anchors, 9-slice panels, `Slider`/`ProgressBar`/`TextInput`, and gamepad/keyboard focus navigation are scheduled for `UI-02`.
* **Compliance**:
  * Verified by `tests/ui_test.cpp`, `tests/debug_test.cpp`, and headless-capable demos (`make ui-demo`, `make debug-demo`, `make editor`).
