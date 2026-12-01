# Archived Milestones, Completed Tasks & Session Logs

Historical record of completed milestones (Milestones 0–11), completed task board items, and past session handoff logs moved out of root [`TASKS.md`](../../TASKS.md) to keep active context lean.

---

## 1. Completed Project Milestones (Milestones 0–11)

- [x] **Milestone 0: Agentic Infrastructure & Foundation**
  - [x] Configure root rules and coding guidelines (`AGENTS.md`)
  - [x] Set up initial operational subagents and skills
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

---

## 2. Completed Task Ledger

| Task ID | Task Description | Status |
| :--- | :--- | :--- |
| `INFRA-01..03` | Initial workspace agent suite and operational skills | `DONE` |
| `BUILD-01..02` | Clean directory tree, top-level Makefile, and submodule-friendly CMakeLists.txt | `DONE` |
| `WIKI-01` | Living Wiki architecture & documentation invariant | `DONE` |
| `PLAT-01` | Abstract window interface and GLFW backend | `DONE` |
| `REND-01..05` | 2D primitives, HAL, `Texture2D`, `RenderQueue`, `Font`, and `Framebuffer` (FBO) | `DONE` |
| `CORE-01..03` | Math primitives, Scene/Tweening library, and centralized `AssetManager` | `DONE` |
| `INP-01..02` | Polling keyboard/mouse/gamepad `Input`, action mapping, and `Clock`/`Timestep` | `DONE` |
| `UI-01` | Immediate-mode 2D UI primitives, mouse hit-testing, and layout helpers | `DONE` |
| `ECS-01..04` | `SparseSet`, generational `EntityManager`, `Registry`, `View<...>`, `HierarchyComponent` & `EntityEvents` | `DONE` |
| `AUD-01`, `SER-01` | `AudioEngine` abstraction and `SaveState` / `ProjectManifest` serialization | `DONE` |
| `LUA-01..03` | Lua 5.4 bindings, ECS script lifecycle + hot-reload, isolated `_ENV` & `EventBus` | `DONE` |
| `DBG-01..02` | `DevConsole` and `StatsOverlay` | `DONE` |
| `GAME-01..03` | Breakout, 2D Platformer, and 5-Room Top-Down Action Adventure demos | `DONE` |
| `EDIT-01..06` | Dear ImGui 2D Editor, Inspector, Gizmos, Sprite Editor & `.scene` Save/Load | `DONE` |
| `PKG-01` | CMake `install` target and living wiki synchronization | `DONE` |

---

## 3. Historical Session Handoff Logs

### Session: 2026-12-01 (Milestone 11 - Engine Architecture Foundations)
* **Completed**:
  * **`LUA-03`**: Implemented `include/engine/core/event_bus.h` (`EventBus::Global()`), per-entity isolated Lua `_ENV` sandboxes in `LuaState`, `engine.emit`/`engine.on` bindings with RAII listener cleanup, and updated `ScriptSystem::Update`.
  * **`INP-02`**: Extended `Input` with `Update()` edge tracking, `BindAction`/`BindActionGamepad`, `IsActionPressed`/`IsActionJustPressed`/`IsActionJustReleased`, GLFW gamepad queries, Lua action bindings, and headless test key simulation.
  * **`REND-05`**: Implemented `Framebuffer` HAL (`include/engine/renderer/framebuffer.h`) and `OpenGLFramebuffer` backend (`src/engine/renderer/opengl_framebuffer.h/.cpp`).
  * **`CORE-03`**: Implemented centralized ref-counted `AssetManager` (`include/engine/core/asset_manager.h`, `src/engine/core/asset_manager.cpp`) for `Texture2D` and `Font` caching.
  * **`ECS-04`**: Implemented data-oriented ECS Object Trees (`include/engine/ecs/hierarchy.h`, `src/engine/ecs/hierarchy.cpp`), `TransformHierarchySystem` (`WorldTransform2DComponent`), cascading `Registry::DestroyEntity`, and per-Registry `EntityEvents` (`EmitTo`, `EmitUp`, `EmitDown`) + Lua bindings.
  * Added unit tests in `tests/m11_test.cpp` and `tests/hierarchy_test.cpp` (74/74 tests passing), `demos/m11_demo` and `demos/hierarchy_demo`, ADR 0007, and updated living wiki pages (`core.md`, `ecs.md`, `input.md`, `renderer.md`, `scripting.md`).

### Session: 2026-11-27 (Session 6 - Input System, Frame Clock & Playable Demo Games)
* **Completed**: Implemented `Timestep`/`Clock`, polling `Input` (`key_codes.h`, `mouse_button_codes.h`, `input.h`), `tests/input_test.cpp` (35/35 passing), `docs/subsystems/input.md`, ADR-0006, `demos/breakout`, and `demos/platformer`.

### Session: 2026-11-24 (Session 5 - Core Math Primitives & Milestone 1 Completion)
* **Completed**: Implemented `Vector2`, `Vector3`, `Vector4`, `Matrix4`, `Transform`, and `MathUtils`, `tests/math_test.cpp` (31/31 passing), `docs/subsystems/math.md`, and ADR-0005.

### Session: 2026-11-24 (Session 4 - 2D Rendering Primitives & Hardware Abstraction Layer)
* **Completed**: Vendored GLAD under `thirdparty/glad`, implemented renderer HAL + `PrimitiveRenderer`, `tests/renderer_test.cpp` (15/15 passing), `demos/primitives`, `docs/subsystems/renderer.md`, and ADR-0004.

### Session: 2026-11-23 (Session 3 - Living Wiki Architecture & Documentation Invariant)
* **Completed**: Created `docs/README.md`, `docs/architecture/overview.md`, `docs/subsystems/core.md`, and initial standards and wiki gatekeeping rules.
