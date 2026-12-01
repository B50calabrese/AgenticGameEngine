# Task Tracking & Session Board

This document tracks all project milestones, active epics, task states, and cross-session handoff logs. Every agent turn that plans, starts, or completes tasks must update this file.

---

## 1. Project Milestones

- [x] **Milestone 0: Agentic Infrastructure & Foundation**
  - [x] Configure root rules and coding guidelines (`AGENTS.md`)
  - [x] Set up operational subagents (`orchestrator`, `hr`, `systems`, `coding`, `optimizer`, `docs`, `analyst`, `researcher`)
  - [x] Set up operational skills (`agent-hiring`, `task-breakdown`, `session-tracking`, `google-cpp-style`, `code-optimization`, `engine-documentation`)
  - [x] Establish ADR directory and initial template
  - [x] Initialize repository structure (`include/`, `src/`, `demos/`, `tests/`, `Makefile`, `CMakeLists.txt`)
- [x] **Milestone 1: Core Foundation & Build System**
  - [x] Submodule-friendly CMake configuration with top-level `Makefile` (`BUILD-01`, `BUILD-02`)
  - [x] Core versioning, logging, assertion macros, and Google Test smoke suite
  - [x] Platform abstraction layer (windowing & OpenGL context via GLFW) (`PLAT-01`)
  - [x] 2D rendering primitives, hardware abstraction layer (HAL), and interactive demo (`REND-01`)
  - [x] Core math primitives (Vector2, Vector3, Vector4, Matrix4, Transform) (`CORE-01`)
- [x] **Milestone 1.5: Input, Frame Clock & Playable Prototypes**
  - [x] Polling keyboard/mouse `Input` system & `Clock`/`Timestep` (`INP-01`)
  - [x] Interactive Breakout demo (`GAME-01`)
  - [x] Interactive 2D Platformer demo (`GAME-02`)
- [x] **Milestone 2: 2D Textures, Sprites & Text Rendering**
  - [x] `Texture2D` abstraction & image loading (`REND-02`)
  - [x] Textured quad batching & `RenderQueue` with Z-sorting (`REND-03`)
  - [x] Font & `TextRenderer` for crisp UI, HUDs, and card text (`REND-04`)
- [x] **Milestone 3: UI, Scene/Tweening & Lua Core**
  - [x] 2D UI primitives, hit-testing (hover/click/drag), and layout helpers (`UI-01`)
  - [x] Scene / Game State Manager & Tweening/Easing library (`CORE-02`)
  - [x] Lua state integration and C++ bindings (`LUA-01`)
- [x] **Milestone 4: Entity Component System (ECS)**
  - [x] Data-oriented contiguous component storage (`SparseSet`) (`ECS-01`)
  - [x] Entity manager with generational IDs & recycling (`ECS-02`)
  - [x] Registry coordinator, `View<...>()`, and deferred destruction (`ECS-03`)
- [x] **Milestone 5: Audio & Save State (Serialization)**
  - [x] Audio engine abstraction for SFX & music playback (`AUD-01`)
  - [x] Serialization & Save State system for runs, settings, and scenes (`SER-01`)
- [x] **Milestone 6: ECS Scripting & Hot-Reload**
  - [x] Scriptable components, card/entity hooks, and hot-reload (`LUA-02`)
- [x] **Milestone 7: Developer & Debugging Tools**
  - [x] In-engine Developer Console / Command Bar (`DBG-01`)
  - [x] Performance & Render Stats Overlay (`DBG-02`)
- [x] **Milestone 8: Showcase Consumer Game (Top-Down Action Adventure)**
  - [x] 5-Room Top-Down Action Adventure with scrolling camera & emergent ECS fire (`GAME-03`)
- [x] **Milestone 9: Cross-Platform 2D Game Editor (Dear ImGui)**
  - [x] Dear ImGui (`docking`) integration & Editor DockSpace shell (`EDIT-01`)
  - [x] Scene Hierarchy & ECS Inspector (`EDIT-02`)
  - [x] 2D Viewport Gizmos, Multi-Scene Tabs & Play/Stop (`EDIT-03`)
  - [x] Lua Script & AudioSource Integration (`EDIT-04`)
  - [x] Built-in Pixel-Art & Animation Editor (`EDIT-05`)
  - [x] Scene Save/Load (`.scene`) (`EDIT-06`)
- [x] **Milestone 10: Submodule & Packaging Polish**
  - [x] CMake `install` target, `docs/README.md` sync, and full test verification (`PKG-01`)
- [x] **Milestone 11: Engine Architecture Foundations**
  - [x] Per-entity isolated Lua `_ENV` environments & `EventBus` signals (`LUA-03`)
  - [x] Input Action Mapping (`JustPressed`/`JustReleased`) & Gamepad support (`INP-02`)
  - [x] `Framebuffer` (FBO / Render Target) HAL (`REND-05`)
  - [x] Centralized `AssetManager` (ref-counted caching & hot-reload) (`CORE-03`)
  - [x] ECS Object Trees (`HierarchyComponent`, world transforms, cascade destroy) & Hierarchical `EntityEvents` (`ECS-04`)
- [ ] **Milestone 12: Indie Visuals, World Building & Real Audio**
  - [ ] Custom 2D `Material` & Shader system with presets + hot-reload (`REND-06`)
  - [ ] Data-driven 2D `ParticleEmitterComponent` (`REND-07`)
  - [ ] `TilemapComponent` (batched rendering + merged AABB colliders) (`REND-08`)
  - [ ] Multi-Clip Animation & State Transitions (`idle`/`run`/`attack` + `on_anim_finished`) (`REND-10`)
  - [ ] Cross-platform real-time audio mixer (`miniaudio` / OpenAL) (`AUD-02`)
- [ ] **Milestone 13: Production In-Game UI & Physics**
  - [ ] Anchored/responsive UI layout, 9-Slice sprites, `ProgressBar`/`Slider`/`TextInput`, focus nav (`UI-02`)
  - [ ] Collision layers/masks, `on_collision_enter`/`exit`, `Raycast2D` / `OverlapCircle` (`PHYS-02`)
  - [ ] `Camera2D` component (smooth follow, deadzone, bounds, zoom, screen shake) (`REND-09`)
- [ ] **Milestone 14: Pro Editor Workflow**
  - [ ] FBO-backed dockable Scene & Game viewport windows + Asset Browser drag-and-drop (`EDIT-07`)
  - [ ] Undo/Redo command stack (`Ctrl+Z` / `Ctrl+Y`) (`EDIT-08`)
  - [ ] Editor tree view & drag-reparent + Tilemap Painter (`EDIT-09`)

---

## 2. Active Task Board

| Task ID | Task Description | Owner | Status | Dependencies |
| :--- | :--- | :--- | :--- | :--- |
| `INFRA-01` | Equip workspace with agent suite and system instructions | Orchestrator | `DONE` | None |
| `INFRA-02` | Create operational skills (hiring, tracking, breakdown, C++) | HR / Docs | `DONE` | `INFRA-01` |
| `INFRA-03` | Onboard `analyst` and `researcher` agents with updated mandates | HR | `DONE` | `INFRA-02` |
| `BUILD-01` | Scaffold clean directory tree and top-level Makefile | Systems | `DONE` | `INFRA-03` |
| `BUILD-02` | Configure submodule-friendly root CMakeLists.txt | Systems / Coding | `DONE` | `BUILD-01` |
| `WIKI-01` | Formalize living Wiki architecture & continuous documentation invariant | Docs / Orchestrator | `DONE` | `BUILD-02` |
| `PLAT-01` | Implement abstract window interface and GLFW backend | Systems / Coding | `DONE` | `BUILD-02` |
| `REND-01` | Implement 2D rendering primitives, HAL (buffers, VAO, shader), and primitives demo | Systems / Coding | `DONE` | `PLAT-01` |
| `CORE-01` | Implement core math primitives (Vector2, Vector3, Matrix4, Transform) | Systems / Coding | `DONE` | `BUILD-02` |
| `INP-01`  | Implement polling Input system (`KeyCode`, `MouseButton`) and `Clock`/`Timestep` | Systems / Coding | `DONE` | `PLAT-01` |
| `GAME-01` | Build interactive Breakout demo game (`demos/breakout`) | Coding | `DONE` | `INP-01`, `REND-01` |
| `GAME-02` | Build interactive 2D Platformer demo game (`demos/platformer`) | Coding | `DONE` | `INP-01`, `REND-01` |
| `REND-02` | Implement `Texture2D` abstraction and image loading (`stb_image`) | Systems / Coding | `DONE` | `REND-01` |
| `REND-03` | Implement textured quad batching & `RenderQueue` (Z-sorting, texture slots) | Systems / Coding | `DONE` | `REND-02` |
| `REND-04` | Implement Font & `TextRenderer` (`stb_truetype` / FreeType) | Systems / Coding | `DONE` | `REND-03` |
| `UI-01`   | Implement 2D UI primitives, mouse hit-testing (hover/click/drag), and layout | Systems / Coding | `DONE` | `REND-04`, `INP-01` |
| `CORE-02` | Implement Scene/State Manager and Tweening/Easing library | Systems / Coding | `DONE` | `CORE-01` |
| `ECS-01`  | Implement data-oriented contiguous component storage (`SparseSet`) | Systems / Coding | `DONE` | `CORE-01` |
| `ECS-02`  | Implement Entity Manager with generational IDs & recycling | Systems / Coding | `DONE` | `ECS-01` |
| `ECS-03`  | Implement Registry coordinator, `View<...>()`, and deferred destruction | Systems / Coding | `DONE` | `ECS-02` |
| `AUD-01`  | Implement Audio engine abstraction (SFX & music playback) | Systems / Coding | `DONE` | `BUILD-02` |
| `SER-01`  | Implement Serialization & Save State system (JSON/binary) | Systems / Coding | `DONE` | `CORE-01` |
| `LUA-01`  | Implement Lua state integration and C++ bindings | Systems / Coding | `DONE` | `CORE-01`, `UI-01` |
| `LUA-02`  | Implement scriptable components, lifecycle hooks, and hot-reload | Systems / Coding | `DONE` | `LUA-01` |
| `DBG-01`  | Implement in-engine Developer Console / Command Bar | Systems / Coding | `DONE` | `UI-01`, `REND-04` |
| `DBG-02`  | Implement Performance & Render Stats Overlay | Systems / Coding | `DONE` | `REND-04` |
| `GAME-03` | Build 5-Room Top-Down Action Adventure (`demos/action_adventure`) | Coding / Docs | `DONE` | `UI-01`, `ECS-03`, `AUD-01`, `SER-01`, `LUA-02` |
| `EDIT-01..06` | Build Dear ImGui 2D Editor, Inspector, Gizmos, Sprite Editor & Scene Save/Load | Systems / Coding | `DONE` | `UI-01`, `ECS-03`, `LUA-02`, `SER-01` |
| `PKG-01`  | Add CMake `install` target and living wiki sync | Systems / Docs | `DONE` | `EDIT-01..06` |
| `LUA-03`  | Implement per-entity isolated Lua `_ENV` environments & `EventBus` | Systems / Coding | `DONE` | `LUA-02` |
| `INP-02`  | Implement Input Action Mapping (`JustPressed`/`JustReleased`) & Gamepad support | Systems / Coding | `DONE` | `INP-01` |
| `REND-05` | Implement `Framebuffer` (FBO / Render Target) HAL | Systems / Coding | `DONE` | `REND-03` |
| `CORE-03` | Implement centralized `AssetManager` (caching & hot-reload) | Systems / Coding | `DONE` | `REND-04`, `AUD-01` |
| `ECS-04`  | Implement ECS Object Trees (`HierarchyComponent`) & Hierarchical `EntityEvents` | Systems / Coding | `DONE` | `ECS-03`, `LUA-03` |
| `REND-06` | Implement custom 2D `Material` & Shader system with presets + hot-reload | Systems / Coding | `TODO` | `REND-05` |
| `REND-07` | Implement data-driven 2D `ParticleEmitterComponent` | Systems / Coding | `TODO` | `REND-03`, `ECS-03` |
| `REND-08` | Implement `TilemapComponent` (batched rendering + merged colliders) | Systems / Coding | `TODO` | `REND-03`, `ECS-03` |
| `REND-10` | Implement multi-clip Animation & State Transitions (`idle`/`run`/`attack`) | Systems / Coding | `TODO` | `REND-03`, `LUA-03` |
| `AUD-02`  | Upgrade `AudioEngine` to cross-platform real-time mixer | Systems / Coding | `TODO` | `AUD-01` |
| `UI-02`   | Implement anchored/responsive UI, 9-Slice sprites, widgets & focus nav | Systems / Coding | `TODO` | `UI-01` |
| `PHYS-02` | Implement collision layers/masks, enter/exit callbacks & `Raycast2D` | Systems / Coding | `TODO` | `ECS-03` |
| `REND-09` | Implement `Camera2D` component (follow, deadzone, bounds, screen shake) | Systems / Coding | `TODO` | `CORE-01`, `ECS-03` |
| `EDIT-07` | Upgrade Editor to FBO-backed Scene/Game viewports & Asset Browser drag-and-drop | Systems / Coding | `TODO` | `REND-05`, `EDIT-01..06` |
| `EDIT-08` | Implement Editor Undo/Redo command stack (`Ctrl+Z` / `Ctrl+Y`) | Systems / Coding | `TODO` | `EDIT-01..06` |
| `EDIT-09` | Implement Editor tree view & drag-reparent + Tilemap Painter | Systems / Coding | `TODO` | `ECS-04`, `REND-08`, `EDIT-07` |

*Status definitions: `TODO`, `IN_PROGRESS`, `REVIEW`, `DONE`, `BLOCKED`.*

---

## 3. Session Handoff Log

Use this section to record progress at the end of each session so future sessions resume with zero ambiguity.

### Session: 2026-12-01 (Milestone 11 - Engine Architecture Foundations)
* **Goal**: Complete **Milestone 11** (`LUA-03`, `INP-02`, `REND-05`, `CORE-03`) with unit tests, a clear interactive demo (`make m11-demo`), and synchronized living wiki documentation.
* **Completed**:
  * **`LUA-03`**: Implemented `include/engine/core/event_bus.h` (`EventBus::Global()`), per-entity isolated Lua `_ENV` sandboxes in `LuaState` (`LoadEntityScript`, `CallEntityFunction`, `SetEntityNumber`, `GetEntityNumber`, `DestroyEntityEnv`), `engine.emit`/`engine.on` bindings with RAII listener cleanup, and updated `ScriptSystem::Update`.
  * **`INP-02`**: Extended `Input` with `Update()` edge tracking, `BindAction`/`BindActionGamepad`, `IsActionPressed`/`IsActionJustPressed`/`IsActionJustReleased`, GLFW gamepad queries (`IsGamepadConnected`, `IsGamepadButtonPressed`, `GetGamepadAxis`), Lua action bindings, and headless test key simulation.
  * **`REND-05`**: Implemented `Framebuffer` HAL (`include/engine/renderer/framebuffer.h`) and `OpenGLFramebuffer` backend (`src/engine/renderer/opengl_framebuffer.h/.cpp`) with RGBA8 color attachment, depth/stencil renderbuffer, `Resize()`, and `GetColorAttachmentTexture()`.
  * **`CORE-03`**: Implemented centralized ref-counted `AssetManager` (`include/engine/core/asset_manager.h`, `src/engine/core/asset_manager.cpp`) for `Texture2D` and `Font` caching with hit/miss telemetry.
  * **`ECS-04`**: Implemented data-oriented ECS Object Trees (`include/engine/ecs/hierarchy.h`, `src/engine/ecs/hierarchy.cpp`) with intrusive sibling links, cycle rejection, `keep_world_transform`, `TransformHierarchySystem` (`WorldTransform2DComponent`), post-order cascading `Registry::DestroyEntity`, and per-Registry `EntityEvents` (`EmitTo`, `EmitUp` bubbling with consumption, `EmitDown` pre-order broadcast with branch pruning) + Lua bindings (`on_self`, `on_entity`, `emit_to`/`emit_up`/`emit_down`, `set_parent`, `get_world_position`, etc.).
  * Added 6 unit tests in `tests/m11_test.cpp` and 11 unit tests in `tests/hierarchy_test.cpp` (**74/74 tests passing**).
  * Built interactive demos `demos/m11_demo/main.cpp` (`make m11-demo`) and `demos/hierarchy_demo/main.cpp` (`make hierarchy-demo`), both headless-verified with `--frames 10`.
  * Authored ADR 0007 (`docs/adr/0007-ecs-hierarchy-and-entity-events.md`) and synchronized living wiki pages (`core.md`, `ecs.md`, `input.md`, `renderer.md`, `scripting.md`).
* **Immediate Next Steps**:
  1. User review of local commit before pushing to `origin/main`.
  2. Proceed to **Milestone 12: Indie Visuals, World Building & Real Audio** (`REND-06`, `REND-07`, `REND-08`, `REND-10`, `AUD-02`).

### Session: 2026-11-27 (Session 6 - Input System, Frame Clock & Playable Demo Games)
* **Goal**: Implement `INP-01` (keyboard/mouse polling + `Clock`/`Timestep`) and build two playable demo games (`GAME-01` Breakout and `GAME-02` 2D Platformer) to validate engine ergonomics prior to ECS.
* **Completed**:
  * Implemented `include/engine/core/timestep.h` and `include/engine/core/clock.h` (`src/engine/core/clock.cpp`).
  * Implemented `include/engine/input/` (`key_codes.h`, `mouse_button_codes.h`, `input.h`) and `src/engine/input/input.cpp`, with automatic active-window binding in `GlfwWindow`.
  * Added `tests/input_test.cpp` (all 35/35 tests passing across engine).
  * Authored living wiki page [docs/subsystems/input.md](docs/subsystems/input.md) and ADR [docs/adr/0006-polling-input-and-frame-timestep.md](docs/adr/0006-polling-input-and-frame-timestep.md).
  * Built `demos/breakout/main.cpp` (`make breakout`) and `demos/platformer/main.cpp` (`make platformer`), both supporting `--frames N` headless validation.
* **Immediate Next Steps**:
  1. User review of local commit before pushing to `main`.
  2. Proceed to **Milestone 2 (ECS)** (`ECS-01`) when ready, using Breakout/Platformer as refactoring testbeds.

### Session: 2026-11-24 (Session 5 - Core Math Primitives & Milestone 1 Completion)
* **Goal**: Implement decoupled, vendor-isolated linear algebra structures (`Vector2`, `Vector3`, `Vector4`, `Matrix4`, `Transform`, `MathUtils`) and complete Milestone 1.
* **Completed**:
  * Implemented `include/engine/math/`: `math_utils.h`, `vector2.h`, `vector3.h`, `vector4.h`, `matrix4.h`, and `transform.h`.
  * Implemented `src/engine/math/`: `matrix4.cpp` (column-major, matrix multiplication, transform point/dir, 4x4 cofactor inversion, determinant, Orthographic, Perspective, LookAt) and `transform.cpp`.
  * Integrated math types with `PrimitiveRenderer` (`BeginBatch(Matrix4)`, `DrawQuad(Vector2, Vector2, Color)`, etc.) and updated primitives demo.
  * Added unit test suite `tests/math_test.cpp` with 16 comprehensive tests (all 31/31 tests passing across engine).
  * Authored living wiki page [docs/subsystems/math.md](docs/subsystems/math.md) and ADR [docs/adr/0005-linear-algebra-and-transform-primitives.md](docs/adr/0005-linear-algebra-and-transform-primitives.md).
  * Completed **Milestone 1 (Core Foundation & Build System)** in full.
* **Immediate Next Steps**:
  1. Commit and push math subsystem to GitHub.
  2. Advance to **Milestone 2 (Entity Component System)** with `ECS-01` (SparseSet component storage).

### Session: 2026-11-24 (Session 4 - 2D Rendering Primitives & Hardware Abstraction Layer)
* **Goal**: Design and build hardware-accelerated 2D rendering primitives (quads, triangles, lines, circles, rect outlines), low-level HAL (VertexBuffer, IndexBuffer, VertexArray, Shader, RenderCommand), and an interactive showcase demo.
* **Completed**:
  * Vendored GLAD OpenGL loader under `thirdparty/glad` with compiler warning suppression (`-w`).
  * Implemented public clean headers under `include/engine/renderer/`: `color.h`, `buffer.h`, `vertex_array.h`, `shader.h`, `render_command.h`, and `primitive_renderer.h`.
  * Implemented OpenGL backend in `src/engine/renderer/`: `opengl_buffer.cpp`, `opengl_vertex_array.cpp`, `opengl_shader.cpp`, `render_command.cpp`, and `primitive_renderer.cpp`.
  * Built unified data-oriented 2D batching engine supporting colored quads, rotated quads, triangles, arbitrary thickness lines, and circles with zero per-frame heap allocations.
  * Added unit test suite in `tests/renderer_test.cpp` (all 15/15 tests passing across engine).
  * Built rich showcase demo `demos/primitives/main.cpp` with `make primitives-demo` (runs on hardware NVIDIA context with headless `--frames` support).
  * Authored living wiki page [docs/subsystems/renderer.md](docs/subsystems/renderer.md) and ADR [docs/adr/0004-rendering-primitives-and-hardware-abstraction.md](docs/adr/0004-rendering-primitives-and-hardware-abstraction.md).
* **Immediate Next Steps**:
  1. Commit and push rendering primitives subsystem to GitHub.
  2. Proceed to `CORE-01` (Core math primitives: Vector2, Vector3, Matrix4).

### Session: 2026-11-23 (Session 3 - Living Wiki Architecture & Documentation Invariant)
* **Goal**: Establish repository documentation as an active, living wiki and enforce documentation invariant across all agents.
* **Completed**:
  * Created structured Wiki portal at [docs/README.md](docs/README.md) with sections for Architecture, Subsystems, Guides, Standards, and ADRs.
  * Authored [docs/architecture/overview.md](docs/architecture/overview.md) detailing layer boundaries and data flow rules.
  * Authored [docs/subsystems/core.md](docs/subsystems/core.md) as the first living subsystem wiki page.
  * Authored [docs/standards/wiki_maintenance.md](docs/standards/wiki_maintenance.md) and [docs/standards/cpp_guidelines.md](docs/standards/cpp_guidelines.md).
  * Promoted `docs` agent to **Chief Wiki Steward** in [.agents/agents/docs.md](.agents/agents/docs.md).
  * Enforced **Wiki Gatekeeper Protocol** in [.agents/agents/orchestrator.md](.agents/agents/orchestrator.md) and [AGENTS.md](AGENTS.md): No major task is marked `DONE` without updating `docs/`.
  * Updated [engine-documentation skill](.agents/skills/engine-documentation/SKILL.md) with living wiki template and SOP.
* **Immediate Next Steps**:
  1. Commit living wiki architecture to git.
  2. Dissect and implement `CORE-01` (Math primitives: Vector2, Vector3, Matrix4) following the new wiki-first invariant.
