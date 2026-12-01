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
| `REND-06` | Custom 2D `Material` & Shader system with presets + hot-reload | `docs/specs/material-shader-system.md` | `TODO` | `REND-05` |
| `REND-07` | Data-driven 2D `ParticleEmitterComponent` | `docs/specs/particle-emitter-2d.md` | `TODO` | `REND-03`, `ECS-03` |
| `REND-08` | `TilemapComponent` (batched rendering + merged AABB colliders) | `docs/specs/tilemap-component.md` | `TODO` | `REND-03`, `ECS-03` |
| `REND-10` | Multi-clip Animation & State Transitions (`idle`/`run`/`attack`) | `docs/specs/multi-clip-animation.md` | `TODO` | `REND-03`, `LUA-03` |
| `AUD-02` | Cross-platform real-time audio mixer (`miniaudio` / OpenAL) | `docs/specs/realtime-audio-mixer.md` | `TODO` | `AUD-01` |

### Milestone 13: Production In-Game UI & Physics
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `UI-02` | Anchored UI layout, 9-Slice sprites, widgets & focus nav | `docs/specs/responsive-ui-widgets.md` | `TODO` | `UI-01` |
| `PHYS-02` | Collision layers/masks, enter/exit callbacks & `Raycast2D` | `docs/specs/collision-layers-raycast.md` | `TODO` | `ECS-03` |
| `REND-09` | `Camera2D` component (follow, deadzone, bounds, screen shake) | `docs/specs/camera-2d-component.md` | `TODO` | `CORE-01`, `ECS-03` |

### Milestone 14: Pro Editor Workflow
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `EDIT-07` | FBO-backed dockable Scene/Game viewports & Asset Browser drag-drop | `docs/specs/editor-fbo-viewports.md` | `TODO` | `REND-05` |
| `EDIT-08` | Editor Undo/Redo command stack (`Ctrl+Z` / `Ctrl+Y`) | `docs/specs/editor-undo-redo.md` | `TODO` | `EDIT-07` |
| `EDIT-09` | Editor tree view & drag-reparent + Tilemap Painter | `docs/specs/editor-tree-tilemap-painter.md` | `TODO` | `ECS-04`, `REND-08`, `EDIT-07` |

---

## 3. Latest Handoff Summary
* **2026-12-01 (`chore/agentic-infra-v2`)**: Consolidated `.agents/agents/` to 4 roles (`orchestrator`, `systems`, `coding`, `reviewer`), added `docs/specs/` state machine, `REVIEW.md`, `scripts/check_spec_gate.sh`, `.github/workflows/ci.yml`, and archived Milestones 0–11 to `docs/archive/tasks_archive.md`.
* **Next Action**: Merge `chore/agentic-infra-v2` after review, then open `docs/specs/material-shader-system.md` (`REND-06`).
