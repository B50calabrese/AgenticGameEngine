---
feature: v020-repo-wide-refactor
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/
  - src/engine/
  - tests/
  - demos/
  - tools/
  - scripts/
  - docs/
  - CMakeLists.txt
  - Makefile
  - CHANGELOG.md
  - AGENTS.md
  - REVIEW.md
  - TASKS.md
  - README.md
  - .agents/
  - .github/workflows/ci.yml
---

# Feature Spec: `v020-repo-wide-refactor`

## Goal & Acceptance Criteria

* **Summary**:
  * Refactor **AgenticGameEngine** repo-wide for `v0.2.0` to enforce a strict 4-layer acyclic dependency DAG with nested sub-package namespaces, single-responsibility modules, hardened static facades and const-correctness, developer-first documentation with 1:1 paired runnable tutorials (`01`–`08`), agent-friendly `CHANGELOG.md` + `docs/migrations/v0.2.md`, and self-enforcing `make check` / CI governance.
* **Functional Requirements**:
  * [x] Strict 4-layer DAG across `include/engine/` and `src/engine/` with nested namespaces matching sub-directories (`app/`, `assets/`, `renderer/{hal,draw2d,effects,sprites,tilemap}/`, ECS wrappers in `ecs/`).
  * [x] `[[deprecated]]` forwarding headers and `using` aliases retained for all moved headers/namespaces across `0.2.x` (removal in `0.3.0`).
  * [x] Module-level umbrella headers (`engine/<module>.h`) and complete `engine/engine.h` (including `font.h`).
  * [x] Split `ecs/components.h` into focused headers (`transform_components.h`, `render_components.h`, `physics_components.h`, `gameplay_components.h` + `components.h` umbrella) and split overgrown `.cpp` hubs (`lua_state.cpp`, `physics_2d.cpp`, `tileset_loader.cpp`, `scene_serializer.cpp`).
  * [x] Relocate `mini_json` to `src/engine/internal/` and extract shared GLSL batch shaders to `src/engine/renderer/internal/batch_shaders.h`.
  * [x] Eliminate all `const_cast` via `const` `Registry::GetView`; key physics contact cache by `Registry::LifetimeHandle()`; harden static facade `Shutdown()`/`Reset()` lifecycles; guard `opengl_framebuffer.cpp` with `#if defined(ENGINE_ENABLE_GLFW)`.
  * [x] Sync all subsystem docs, guides, and ADRs (`0018`, `0019`); purge stale `make editor` references; fix `docs/subsystems/renderer.md`; add API Decision Matrix & Canonical Frame Loop cheat sheet; fold old `05_end_to_end_systems.md` into `docs/guides/end_to_end_systems_guide.md`.
  * [x] Pair `docs/tutorials/01..08` 1:1 with runnable `demos/tutorials/01..08` (`make tut-01`..`tut-08`, `--frames N`).
  * [x] Bump version to `0.2.0` (`CMakeLists.txt`, `src/engine/core/version.cpp`); add root `CHANGELOG.md`, `docs/migrations/v0.2.md`, and `## Changelog & Migration Impact` in `docs/specs/TEMPLATE.md`.
  * [x] Add `scripts/check_architecture.py`, expand `scripts/check_docs.py`, wire `make check` into `Makefile` & `.github/workflows/ci.yml`, and codify all gates in `AGENTS.md`, `REVIEW.md`, and `.agents/skills/`.
* **Non-Functional Constraints & Edge Cases**:
  * Zero vendor header leakage (`GLFW`, `GLAD`, `OpenGL`, `ImGui`, `Lua`, `miniaudio`) and zero `using namespace` in `include/engine/`.
  * Zero per-frame heap allocations in hot loops (`Update`/`Render`/physics).
  * Every slice must independently compile cleanly, pass `make test`, `make format`, and `make check` (once introduced in Slice 1).
  * All `demos/tutorials/01..08` must pass headless `--frames 5` smoke tests.
* **Acceptance Criteria**:
  * [x] All 8 slices implemented, reviewed against `REVIEW.md`, and passing `make format`, `make build`, `make test`, `make check`, and `make age-tool-test` / `make sprite-pipeline-test`.
  * [x] Version bumped to `0.2.0`, `CHANGELOG.md` and `docs/migrations/v0.2.md` complete with machine-friendly `Old -> New` mappings.
  * [x] Zero edits outside `allowed_paths` and clean working tree (no scratch files / `imgui.ini`).

---

## Architecture & Public API Contract

*(Locked in [ADR 0019](../adr/0019-repo-wide-package-layering-versioning-and-governance.md).)*

* **Layering & Sub-Package Surface**:
  * **Layer 0**: `core/` (`engine::core`), `math/` (`engine::math`), `platform/` (`engine::platform`)
  * **Layer 1**: `input/` (`engine::input`), `audio/` (`engine::audio`), `assets/` (`engine::assets`), `ui/` (`engine::ui`), `serialization/` (`engine::serialization`: `SaveState`, `ProjectManifest`), `renderer/hal/` (`engine::renderer::hal`), `renderer/draw2d/` (`engine::renderer::draw2d`), `renderer/effects/` (`engine::renderer::effects`), `renderer/sprites/` (`engine::renderer::sprites`), `renderer/tilemap/` (`engine::renderer::tilemap`)
  * **Layer 2**: `ecs/` (`engine::ecs`: storage/hierarchy/events, split component headers + `components.h` umbrella, `animation_system.h`, `camera_2d_system.h`, `lighting_2d_system.h`, `particle_system.h`, `composite_sprite_component.h`, `tilemap_component.h`, `scene_serializer.h`), `physics/` (`engine::physics`), `scripting/` (`engine::scripting`), `debug/` (`engine::debug`)
  * **Layer 3**: `app/` (`engine::app`: `Application`)
  * **Umbrellas**: `include/engine/<module>.h` + complete `include/engine/engine.h` (adding `font.h`).

* **8-Slice Execution Plan (Neon -> Helium)**:
  1. **Slice 1 — Governance Baseline & Automated Guardrails**: Add `scripts/check_architecture.py` (initially reporting/ratcheting as later slices land, then strictly enforcing), expand `scripts/check_docs.py`, add `make check` to `Makefile`, update `AGENTS.md`, `REVIEW.md`, `.agents/skills/`, `docs/specs/TEMPLATE.md`, and `.github/workflows/ci.yml`.
  2. **Slice 2 — Foundation & Facade Hardening (`const` views, guards, `mini_json`, `batch_shaders.h`)**: Add `const` `Registry::GetView`, remove all 5 `const_cast` sites in `physics_2d.cpp` and `debug_draw_2d.cpp`, key physics contact cache via `Registry::LifetimeHandle()`, add `#if defined(ENGINE_ENABLE_GLFW)` guards to `opengl_framebuffer.cpp`, harden static facade `Shutdown()`/`Reset()`, move `mini_json` to `src/engine/internal/`, and extract `src/engine/renderer/internal/batch_shaders.h`.
  3. **Slice 3 — Sub-Package Relocations (`app/`, `assets/`, `ecs/` wrappers, `renderer/*`) + Forwarding Headers**: Move `Application` -> `app/`, `AssetManager` -> `assets/`, ECS wrappers & `SceneSerializer` -> `ecs/`, sub-package `renderer/{hal,draw2d,effects,sprites,tilemap}/` with nested namespaces, add module umbrella headers + fix `engine.h` (`font.h`), and retain `[[deprecated]]` forwarding headers/aliases for `0.2.x`.
  4. **Slice 4 — Split `ecs/components.h` & Overgrown `.cpp` Hubs**: Split `ecs/components.h` into `{transform,render,physics,gameplay}_components.h` (+ umbrella), split `lua_state.cpp`, `physics_2d.cpp`, `tileset_loader.cpp`, and `scene_serializer.cpp` into focused domain translation units, and update `CMakeLists.txt`.
  5. **Slice 5 — Migrate Internal Targets (`tests/`, `demos/`, `tools/`)**: Update `tests/`, `demos/`, and `tools/` to include the new sub-package paths and nested namespaces cleanly (zero deprecation warnings during internal build).
  6. **Slice 6 — Docs Sync, Decision Matrix & Frame Loop Cheat Sheet**: Repair `docs/subsystems/renderer.md`, purge stale `make editor` references, sync all `docs/subsystems/*` and `docs/guides/*`, add the API Decision Matrix and Canonical Frame Loop & Render Pass Ordering cheat sheet, and fold `docs/tutorials/05_end_to_end_systems.md` into `docs/guides/end_to_end_systems_guide.md`.
  7. **Slice 7 — 1:1 Paired Runnable Tutorials (`01`–`08`)**: Update `docs/tutorials/01..04` + `demos/tutorials/01..04`, add paired `05` (Virtual Resolution + `UIContext`), `06` (`CompositeSprite` + Spatial `AudioEngine`), `07` (`AStarGrid2D` + `SceneSerializer`), `08` (`DebugDraw2D` + `DevConsole`), add `make tut-05..08`, and verify all 8 headless (`--frames 5`).
  8. **Slice 8 — Version Bump, `CHANGELOG.md`, Migration Guide & Final Gate**: Bump `CMakeLists.txt` and `src/engine/core/version.cpp` to `0.2.0`, author root `CHANGELOG.md` + `docs/migrations/v0.2.md` with complete `Old -> New` mappings, tighten `scripts/check_architecture.py` + `scripts/check_docs.py` to hard-fail mode, update `TASKS.md`, and run full repo-wide verification.

* **Build / ADR Impact**:
  * CMake / Makefile changes: Updated source lists for split `.cpp` files, `tut-05..08` targets, `make check`, version `0.2.0`.
  * ADR: [0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md).

---

## Changelog & Migration Impact

* **Version**: `0.1.0` -> `0.2.0` (SemVer minor bump with `[[deprecated]]` forwarding headers retained for `0.2.x`; removal in `0.3.0`).
* **Changelog Entry**: Root `CHANGELOG.md` (`[0.2.0]`) with machine-friendly `Migration (Breaking)` `Old -> New` include and namespace mapping table.
* **Migration Guide**: `docs/migrations/v0.2.md` step-by-step upgrade checklist for downstream submodule consumers.

---

## Implementation & Verification Log

*(Filled by `coding` as each slice completes.)*

* **Slice 1 — Governance Baseline & Automated Guardrails (`DONE`)**:
  * Added [scripts/check_architecture.py](../../scripts/check_architecture.py) (4-layer DAG, vendor isolation, `using namespace`, `const_cast`, raw-pointer static cache, warn-only 500 LOC threshold, `--baseline` mode).
  * Expanded [scripts/check_docs.py](../../scripts/check_docs.py) with `--strict` (`make editor` ban, 100% `include/engine/` doc coverage, `CHANGELOG.md` diff check on `include/engine/` edits).
  * Wired `make check` into `Makefile` and `.github/workflows/ci.yml` (plus `make age-tool-test`).
  * Updated `AGENTS.md`, `REVIEW.md`, `docs/specs/TEMPLATE.md` (`## Changelog & Migration Impact`), and `.agents/skills/{engine-documentation,google-cpp-style,task-breakdown}/SKILL.md`.
  * Verification:
    * `python3 scripts/check_architecture.py --baseline` → `BASELINE (16 error(s), 8 warning(s))` (10 layer violations, 5 `const_cast`, 1 raw `Registry*` static map, 8 LOC warnings).
    * `make docs-check` → `PASS (72 markdown files checked, 29 headers verified).`
* **Slice 2 — Foundation & Facade Hardening (`DONE`)**:
  * Added `Registry::ConstView<Ts...>` and `const` `Registry::GetView<Ts...>()` in `include/engine/ecs/registry.h`.
  * Eliminated all 5 `const_cast` sites in `src/engine/debug/debug_draw_2d.cpp` and `src/engine/physics/physics_2d.cpp`.
  * Keyed `physics_2d.cpp` contact cache by `Registry::LifetimeHandle()` (`std::weak_ptr`) with automatic expired-entry pruning; added `Physics2DTest.ConstQueriesAndLifetimeSafeContactCache` in `tests/physics_test.cpp`.
  * Guarded `src/engine/renderer/opengl_framebuffer.cpp` with `#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)`.
  * Added `Input::Reset()`, `RenderCommand::Shutdown()`, `AssetManager::Shutdown()`, and `Log::Reset()`.
  * Relocated `mini_json.{h,cpp}` to `src/engine/internal/` (`namespace engine::internal`) and extracted shared `kBatchVertexShaderSrc` to `src/engine/renderer/internal/batch_shaders.h`.
  * Fixed pre-existing broken `target_link_libraries(composite_sprite_test` syntax in `tests/CMakeLists.txt` (from `origin/main`).
  * Verification:
    * `make format`, `make build`, `make test` → `100% tests passed, 0 tests failed out of 162` (1.92s).
    * `python3 scripts/check_architecture.py --baseline` → `BASELINE (10 error(s), 8 warning(s))` (0 `CONST_CAST`, 0 `RAW_PTR_STATIC_CACHE`).
    * `make docs-check` → `PASS (72 markdown files checked, 29 headers verified).`
* **Slice 3A — Layer Separation (`app/`, `assets/`, `ecs/` wrappers, `renderer/effects/` split) (`DONE`)**:
  * Moved `Application`/`AppConfig`/`ScaleMode`/`ViewportRect` → `include/engine/app/application.h` + `src/engine/app/application.cpp` (`engine::app`, Layer 3).
  * Moved `AssetManager` → `include/engine/assets/asset_manager.h` + `src/engine/assets/asset_manager.cpp` (`engine::assets`, Layer 1).
  * Moved `SceneSerializer` → `include/engine/ecs/scene_serializer.h` + `src/engine/ecs/scene_serializer.cpp` (`engine::ecs`, Layer 2).
  * Moved `Camera2D*` → `include/engine/ecs/camera_2d_system.h` + `src/engine/ecs/camera_2d_system.cpp` (`engine::ecs`).
  * Split `Lighting2D`: pure Layer 1 `LightRenderer2D`/`PointLight2D` in `include/engine/renderer/effects/lighting_2d.h` (`engine::renderer::effects`) and Layer 2 `PointLight2DComponent`/`CollectLights`/`Lighting2DSystem` in `include/engine/ecs/lighting_2d_system.{h,cpp}` (`engine::ecs`).
  * Split `ParticleSystem`: pure Layer 1 `Particle`/`ParticleEmitterConfig` in `include/engine/renderer/effects/particle_system.h` (`engine::renderer::effects`) and Layer 2 `ParticleEmitterComponent`/`ParticleSystem` in `include/engine/ecs/particle_system.{h,cpp}` (`engine::ecs`).
  * Retained `[[deprecated]]` forwarding headers (`@deprecated-forwarding-header`) at all 6 old paths (`core/{application,asset_manager}.h`, `serialization/scene_serializer.h`, `renderer/{camera_2d,lighting_2d,particle_system}.h`).
  * Added missing `engine/renderer/font.h` to `include/engine/engine.h`; updated `debug_draw_2d.{h,cpp}`, `ecs/render_components.h`, `CMakeLists.txt`, `scripts/check_docs.py`, `docs/subsystems/core.md`, and migrated 34 internal files (`demos/`, `tools/`, `tests/`).
  * Verification:
    * `make format`, `make build`, `make test` → `100% tests passed, 0 tests failed out of 162` (1.89s).
    * `make check` (STRICT) → `architecture-check PASS (0 error(s), 8 warning(s))` & `docs-check PASS (72 markdown files checked, 31 headers verified)`.
* **Slice 3B — Renderer Sub-Packaging (`hal/`, `draw2d/`, `effects/`, `sprites/`, `tilemap/`), Module Umbrellas & Full Internal Migration (`DONE`)**:
  * Sub-packaged all 21 remaining renderer headers into `include/engine/renderer/{hal,draw2d,effects,sprites,tilemap}/` with matching nested namespaces (`engine::renderer::hal`, `draw2d`, `effects`, `sprites`, `tilemap`).
  * Retained `[[deprecated]]` forwarding headers (`@deprecated-forwarding-header`) at all old flat `include/engine/renderer/*.h` paths; marked `TilemapComponent` alias and `engine::ui::AnchorRect` `[[deprecated]]`.
  * Created 14 module-level umbrella headers (`include/engine/{core,math,platform,input,audio,assets,renderer,ui,serialization,ecs,physics,scripting,debug,app}.h`) and simplified `include/engine/engine.h` to include them in DAG order.
  * Migrated 87+ internal files across `include/`, `src/`, `tests/`, `demos/`, and `tools/` to canonical nested namespaces (plus `DeprecatedCompatTest` in `tests/core_test.cpp`).
  * Verification:
    * `make format`, `make build`, `make test` → `100% tests passed, 0 tests failed out of 163` (1.94s), **0** `-Wdeprecated-declarations` warnings.
    * `make check` (STRICT) → `architecture-check PASS (0 error(s), 8 warning(s))` & `docs-check PASS (72 markdown files checked, 31 headers verified)`.
* **Slice 4 — Split `ecs/components.h` & Overgrown `.cpp` Hubs (`DONE`)**:
  * Split `include/engine/ecs/components.h` into `{transform_components,sprite_component,physics_components,gameplay_components}.h` with `components.h` as umbrella; updated `ecs.h`, `render_components.h`, and `lighting_2d_system.h`.
  * Split `lua_state.cpp` (1,344 LOC) → `lua_state.cpp` (438) + `lua_bindings_world.cpp` (455) + `lua_bindings_events.cpp` (353) + `lua_state_internal.h`.
  * Split `physics_2d.cpp` (795 LOC) → `physics_2d.cpp` (429) + `physics_2d_narrowphase.cpp` (158) + `physics_2d_queries.cpp` (219) + `physics_2d_internal.h`.
  * Split `tileset_loader.cpp` (751 LOC) → `tileset_loader.cpp` (224) + `tileset_loader_parse.cpp` (538) + `tileset_loader_internal.h`.
  * Split `scene_serializer.cpp` (670 LOC) → `scene_serializer.cpp` (458) + `scene_serializer_read.cpp` (246) + `scene_serializer_internal.h`.
  * Registered all split translation units in `CMakeLists.txt`.
  * Verification:
    * `make format`, `make build`, `make test` → `100% tests passed, 0 tests failed out of 163` (1.89s).
    * `make check` (STRICT) → `architecture-check PASS (0 error(s), 5 warning(s))` & `docs-check PASS (72 markdown files checked, 31 headers verified)`.
* **Slice 6 — Docs Sync, API Decision Matrix, Frame Loop Cheat Sheet & Tutorial 05 Fold (`DONE`)**:
  * Purged all 6 stale `make editor` references (`demos/README.md`, `docs/guides/ui_debug_and_tools_guide.md`, `docs/subsystems/{audio_serialization,platform,scripting}.md`).
  * Synced `docs/subsystems/{core,math,debug,ecs,renderer,audio_serialization,input,ui}.md` and `docs/architecture/overview.md` with the 4-layer DAG, nested renderer sub-packages, split components, `TextureAtlas`, `TimerManager`, `DebugDraw2D`, `AStarGrid2D`, `Random`, `SpatialHash`, `ConstView`, and facade `Shutdown()`/`Reset()` lifecycles.
  * Added [docs/guides/api_decision_matrix.md](../guides/api_decision_matrix.md) and [docs/guides/frame_loop_and_render_passes.md](../guides/frame_loop_and_render_passes.md).
  * Folded `docs/tutorials/05_end_to_end_systems.md` → `docs/guides/end_to_end_systems_guide.md`; updated `docs/README.md` and `docs/tutorials/README.md`.
  * Verification:
    * `python3 scripts/check_docs.py --strict` → `docs-check PASS (strict) (74 markdown files checked, 31 headers verified).`
    * `make check` → `PASS` (0 architecture errors, 5 warn-only LOC notices).
* **Slice 7 — 1:1 Paired Runnable Tutorials (`01`–`08`) (`DONE`)**:
  * Synced `docs/tutorials/01..04_*.md` to `v0.2.0` canonical namespaces.
  * Added 4 new paired runnable tutorials + CMake/Makefile targets (`tut-05..08`): `05_virtual_res_and_ui`, `06_composite_sprites_audio`, `07_astar_and_serialization`, `08_debug_draw_and_console`.
  * Updated `docs/tutorials/README.md`, `demos/README.md`, and `docs/README.md`.
  * Verification: all 8 tutorials passed headless `--frames 5` smoke tests (`PASS tut_01`..`tut_08`).
* **Slice 8 — Version Bump, `CHANGELOG.md`, Migration Guide & Strict Final Gate (`DONE`)**:
  * Bumped version to `0.2.0` in `CMakeLists.txt`, `src/engine/core/version.cpp`, and `tests/core_test.cpp`.
  * Added root `CHANGELOG.md` (`Migration (Breaking)` `Old -> New` table) and `docs/migrations/v0.2.md`; linked both from `docs/README.md`, `docs/guides/api_decision_matrix.md`, and `README.md`.
  * Enabled strict mode by default in `scripts/check_docs.py` (including untracked `CHANGELOG.md` detection).
  * Synced `README.md` (quick-start snippet, commands, project tree) and `TASKS.md` (2,357 bytes).
  * Final Verification:
    * `clang-format --dry-run --Werror` → `PASS`
    * `make build` → `PASS` (0 deprecation warnings)
    * `make test` → `100% tests passed, 0 tests failed out of 163` (1.87s)
    * `make age-tool-test` → `Ran 9 tests ... OK`
    * `make sprite-pipeline-test` → `Ran 5 tests ... OK`
    * `make check` → `architecture-check PASS (0 error(s), 5 warning(s))` & `docs-check PASS (strict) (79 markdown files checked, 31 headers verified)`
    * Tutorials `tut_01..tut_08 --frames 5` → `8/8 PASS`

---

## Review Findings

*(Audited against `REVIEW.md` invariants.)*

* **Blockers**: None. Zero reverse-layer includes, zero vendor header leakage, zero `using namespace` in headers, zero `const_cast`, zero raw `Registry*` static caches, 100% header doc coverage, `CHANGELOG.md` + `docs/migrations/v0.2.md` present, all test/build/format/check gates passing.
* **Majors**: None.
* **Nits (warn-only LOC notices for future polish)**:
  * 5 `.cpp` files remain slightly over the 500-LOC soft threshold (`audio_engine.cpp` 563, `primitive_renderer.cpp` 611, `tilemap.cpp` 616, `tileset_loader_parse.cpp` 538, `visual_catalog.cpp` 564).
  * Pre-existing CMake CMP0169 dev warnings for `FetchContent_Populate(lua/miniaudio)` in `CMakeLists.txt` (untouched to keep diff scoped).
