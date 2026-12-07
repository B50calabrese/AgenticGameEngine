# Active Task Board

Active roadmap and in-flight feature specs for **AgenticGameEngine**.
* **Workflow & Spec State Machine**: [`docs/specs/README.md`](docs/specs/README.md) ([Template](docs/specs/TEMPLATE.md))
* **Completed History (Milestones 0–11 & Session Logs)**: [`docs/archive/tasks_archive.md`](docs/archive/tasks_archive.md)

---

## 1. Active Feature Specs (`docs/specs/`)

_No feature specs currently in flight. To start an item below, `orchestrator` creates `docs/specs/<feature>.md` from `docs/specs/TEMPLATE.md`._

---

## 2. Upcoming Milestones & Backlog

### Milestone 12: Indie Visuals, World Building & Real Audio
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `REND-06` | Custom 2D `Material` & Shader system with presets + hot-reload | `docs/specs/material-shader-system.md` | `DONE` | `REND-05` |
| `REND-07` | Data-driven 2D `ParticleEmitterComponent` | `docs/specs/particle-emitter-2d.md` | `DONE` | `REND-03`, `ECS-03` |
| `REND-08` | `TilemapComponent` (batched rendering + merged AABB colliders) | `docs/specs/tilemap-component.md` | `DONE` | `REND-03`, `ECS-03` |
| `REND-10` | Multi-clip Animation & State Transitions (`idle`/`run`/`attack`) | `docs/specs/multi-clip-animation.md` | `DONE` | `REND-03`, `LUA-03` |
| `AUD-02` | Cross-platform real-time audio mixer (`miniaudio` / OpenAL) | `docs/specs/realtime-audio-mixer.md` | `DONE` | `AUD-01` |

### Milestone 13: Production In-Game UI & Physics
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `UI-02` | Anchored UI layout, 9-Slice sprites, widgets & focus nav | `docs/specs/responsive-ui-widgets.md` | `DONE` | `UI-01` |
| `PHYS-02` | Collision layers/masks, enter/exit callbacks & `Raycast2D` | `docs/specs/collision-layers-raycast.md` | `DONE` | `ECS-03` |
| `REND-09` | `Camera2D` component (follow, deadzone, bounds, screen shake) | `docs/specs/camera-2d-component.md` | `DONE` | `CORE-01`, `ECS-03` |

### Milestone 14: Pro Editor Workflow
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `EDIT-07` | FBO-backed dockable Scene/Game viewports & Asset Browser drag-drop | `docs/specs/editor-fbo-viewports.md` | `DONE` | `REND-05` |
| `EDIT-08` | Editor Undo/Redo command stack (`Ctrl+Z` / `Ctrl+Y`) | `docs/specs/editor-undo-redo.md` | `TODO` | `EDIT-07` |
| `EDIT-09` | Editor tree view & drag-reparent + Tilemap Painter | `docs/specs/editor-tree-tilemap-painter.md` | `TODO` | `ECS-04`, `REND-08`, `EDIT-07` |

---

## 3. Latest Handoff Summary
* **2026-12-07 (`refactor/tools-dir-and-editor-app`)**: Extracted `editor` and `age_runtime` out of `demos/` into `tools/` (with `ENGINE_BUILD_TOOLS` CMake option), moved sample `.scene`/`.lua` files into `demos/editor_samples/`, refactored `tools/editor/main.cpp` into `EditorApp` (`editor_app.*`) and `DrawMainMenuBar` (`menu_bar.*`), updated CMake/Makefile/CI/`tests/CMakeLists.txt`, and synced `README.md`, `demos/README.md`, `AGENTS.md`, and `docs/guides/submodule_guide.md`.
* **2026-12-07 (`EDIT-07` — `feat/edit-07-fbo-viewports`)**: Implemented FBO-backed dockable `Scene` and `Game` viewports (`demos/editor/viewport_panel.*`), viewport coordinate helpers (`demos/editor/viewport_math.h`), cached `Asset Browser` (`demos/editor/asset_browser_model.*`, `demos/editor/asset_browser_panel.*`) with `AGE_ASSET_PATH` drag-and-drop to `Scene` and `Inspector`, `Camera2DComponent` inspector editing, and in-editor Play/Stop scene snapshot restoration. Added 5 unit tests in `tests/editor_viewport_asset_test.cpp` (**105/105 passing**).
* **2026-12-02 (Milestone 13 — `feat/milestone-13-ui-physics-camera`)**: Completed `UI-02` (`AnchorRect`, `NineSlicePanel`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`, keyboard focus nav + GLFW char callback), `PHYS-02` (collision layers/masks, stateful `collision_enter`/`exit` & `trigger_enter`/`exit` `EntityEvents`, `Raycast2D`, `OverlapCircle`, `OverlapBox` + Lua bindings), and `REND-09` (`Camera2DComponent` / `Camera2DSystem` with deadzone follow, bounds clamping, zoom, trauma shake, and `ScreenToWorld`/`WorldToScreen`). Added `make m13-demo`, 5 unit tests (**84/84 passing**), ADR 0014, and synced wiki docs.
* **2026-12-02 (Milestone 12)**: Completed `REND-06` (`Material2D` presets + hot-reload), `REND-07` (`ParticleEmitterComponent` / `ParticleSystem`), `REND-08` (`TilemapComponent` + greedy merged AABB colliders), `REND-10` (multi-row `SpriteAnimation` + `AnimationSystem` + `"anim_finished"` events), and `AUD-02` (`miniaudio` real-time mixer with null fallback). Added `make m12-demo`, 5 unit tests (**79/79 passing**), ADR 0013, and synced wiki docs.
* **2026-12-01 (`chore/agentic-infra-v2`)**: Consolidated `.agents/agents/` to 4 roles (`orchestrator`, `systems`, `coding`, `reviewer`), added `docs/specs/` state machine, `REVIEW.md`, `scripts/check_spec_gate.sh`, `.github/workflows/ci.yml`, and archived Milestones 0–11 to `docs/archive/tasks_archive.md`.
* **Next Action**: Review/merge `feat/edit-07-fbo-viewports` and `refactor/tools-dir-and-editor-app`, then proceed to **`EDIT-08`** (Editor Undo/Redo command stack) and **`EDIT-09`** (Editor tree view & drag-reparent + Tilemap Painter) on `tools/editor/`.
