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

### Milestone 15: 2D Lighting & Post-Processing
| ID | Feature | Planned Spec | Status | Deps |
| :--- | :--- | :--- | :--- | :--- |
| `REND-11` | 2D Point Lighting (`LightRenderer2D`) & Ping-Pong `PostProcessor` | `docs/specs/lighting-post-processing.md` | `DONE` | `REND-05`, `REND-06` |

---

## 3. Latest Handoff Summary
* **2026-12-10 (`spritesheet-multilayer-tilemap-serialization` — `feat/spritesheet-multilayer-tilemap-serialization`)**: Upgraded sprite sheet rendering (`TextureFilter::kNearest`/`kLinear`, `TextureWrap::kClampToEdge`/`kRepeat`, `SpriteDrawParams` with `flip_x`/`flip_y`/`pivot`/`anchor_at_pivot`, `RenderQueue` support, non-uniform `SpriteFrame` clips with per-frame durations & `"anim_frame"` `AnimationSystem` events), added `TileFlagBits` + multi-layer `TileLayer` + flag/shape-aware greedy collider baking (`TilemapSystem` trigger/layer/mask sync), extended `SceneSerializer` for full round-trip (`TilemapComponent`, multi-clip `SpriteComponent`, `BoxCollider2DComponent` layers, `HierarchyComponent` parent links), added `demos/tech/sprites_tilemaps/` (`make tech-sprites-tilemaps`), synced subsystem docs, and expanded unit tests (**120/120 passing**).
* **2026-12-10 (`tileset-utilities-lua-loader` — `feat/tileset-utilities-lua-loader`)**: Added standalone `engine::renderer::Tileset` utilities (`ComputeTileUV` by ID or `(col, row)` with margin/spacing and optional `half_texel_inset`, bounds helpers, `TileMetadata`, `AutotileMask`, `AutotileRule`, `ApplyAutotiling`, and `Tilemap::ApplyTileset`) plus sandboxed `TilesetLoader` (`LoadFromFile`/`LoadFromString`) loading `.lua` tileset configs cleanly through `AssetManager::ResolvePath`/`GetTexture` without Lua header leakage in `include/engine/`. Recorded ADR 0016, synced `docs/subsystems/renderer.md` and `docs/guides/lua_scripting_reference.md`, and added 4 unit tests in `tests/tileset_test.cpp` (**112/112 passing**).
* **2026-12-10 (`header-naming-and-ecs-wrappers` — `feat/header-naming-and-ecs-wrappers`)**: Audited `include/engine/` and separated standalone value types from ECS wrappers: renamed standalone grid to `engine::renderer::Tilemap` (adding `InBounds`, `Fill`, `Clear`, `TryGetTile`, `WorldToTile`, `TileToWorld`, `GetWorldSize`, `BakeTilemapColliders`, `RenderTilemap`, with `TilemapComponent` alias), added `engine::ecs::TilemapComponent` + `engine::ecs::TilemapSystem` (`Render`, `SyncColliders`, `SyncAllDirtyColliders`, `ClearColliders`), added explicit `engine::ecs` forwarding aliases in `include/engine/ecs/render_components.h`, added verb-prefixed `engine::ui::ComputeAnchoredRect`, recorded ADR 0015, and added 3 unit tests in `tests/tilemap_ecs_test.cpp` (**108/108 passing**).
* **2026-12-08 (`REND-11` — `feat/rend-11-lighting-postprocess`)**: Added `RenderCommand::SetBlendMode(BlendMode)` (`kAlpha`/`kAdditive`/`kMultiply`/`kNone`), `LightRenderer2D` / `PointLight2DComponent` / `PointLight2D` (`include/engine/renderer/lighting_2d.h`) with offscreen additive lightmap & multiplicative compositing, and ping-pong `PostProcessor` (`include/engine/renderer/post_processor.h`) with 6 shader presets (`kVignette`, `kBloom`, `kCrt`, `kChromaticAberration`, `kScreenFade`, `kColorGrade`). Added `demos/lighting_demo` (`make lighting-demo`), 5 unit tests in `tests/lighting_postprocess_test.cpp` (**105/105 passing**), and updated `docs/subsystems/renderer.md` + `demos/README.md`.
* **2026-12-02 (Milestone 13 — `feat/milestone-13-ui-physics-camera`)**: Completed `UI-02` (`AnchorRect`, `NineSlicePanel`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`, keyboard focus nav + GLFW char callback), `PHYS-02` (collision layers/masks, stateful `collision_enter`/`exit` & `trigger_enter`/`exit` `EntityEvents`, `Raycast2D`, `OverlapCircle`, `OverlapBox` + Lua bindings), and `REND-09` (`Camera2DComponent` / `Camera2DSystem` with deadzone follow, bounds clamping, zoom, trauma shake, and `ScreenToWorld`/`WorldToScreen`). Added `make m13-demo`, 5 unit tests (**84/84 passing**), ADR 0014, and synced wiki docs.
* **2026-12-02 (Milestone 12)**: Completed `REND-06` (`Material2D` presets + hot-reload), `REND-07` (`ParticleEmitterComponent` / `ParticleSystem`), `REND-08` (`TilemapComponent` + greedy merged AABB colliders), `REND-10` (multi-row `SpriteAnimation` + `AnimationSystem` + `"anim_finished"` events), and `AUD-02` (`miniaudio` real-time mixer with null fallback). Added `make m12-demo`, 5 unit tests (**79/79 passing**), ADR 0013, and synced wiki docs.
* **2026-12-01 (`chore/agentic-infra-v2`)**: Consolidated `.agents/agents/` to 4 roles (`orchestrator`, `systems`, `coding`, `reviewer`), added `docs/specs/` state machine, `REVIEW.md`, `scripts/check_spec_gate.sh`, `.github/workflows/ci.yml`, and archived Milestones 0–11 to `docs/archive/tasks_archive.md`.
* **Next Action**: Review/merge `feat/edit-07-fbo-viewports` and `refactor/tools-dir-and-editor-app`, then proceed to **`EDIT-08`** (Editor Undo/Redo command stack) and **`EDIT-09`** (Editor tree view & drag-reparent + Tilemap Painter) on `tools/editor/`.
