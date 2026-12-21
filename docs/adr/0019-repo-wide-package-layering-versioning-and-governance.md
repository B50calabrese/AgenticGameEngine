# 0019: Repo-Wide Package Layering, Versioning & Agent Governance

* **Status**: Accepted
* **Date**: 2026-12-20
* **Author(s)**: Systems Architect (Neon)
* **Deciders**: Repository Maintainer & Engine Architecture Review

## Context and Problem Statement

After Milestones 12–15, Tier 1–2 gameplay additions, composite sprites, and the Emberkeep showcase, **AgenticGameEngine** accumulated several structural pressures:

1. **Cross-Layer Include Cycles**: `include/engine/renderer/{camera_2d,lighting_2d,particle_system}.h` pull in `engine/ecs/*`; `include/engine/core/asset_manager.h` pulls in `engine/renderer/{font,texture}.h`; and `include/engine/core/application.h` (Layer 3 app runner) resides inside `core/`.
2. **Overgrown Hubs & Shared Internals**: `lua_state.cpp` (1,343 LOC), `physics_2d.cpp` (763 LOC), `tileset_loader.cpp` (750 LOC), and `scene_serializer.cpp` (671 LOC) combine multiple domains; `mini_json` lives inside `src/engine/renderer/`; GLSL batch shader boilerplate is duplicated between `primitive_renderer.cpp` and `material.cpp`.
3. **Facade & Const-Correctness Gaps**: `physics_2d.cpp` holds a raw `const Registry*` static contact cache; `physics_2d.cpp` and `debug_draw_2d.cpp` use `const_cast` because `Registry::GetView` lacks a `const` overload; `opengl_framebuffer.cpp` lacks `#if defined(ENGINE_ENABLE_GLFW)` guards; `include/engine/engine.h` omits `font.h`.
4. **Documentation & Governance Drift**: Duplicate ADR `0017` (now renumbered to `0018`), stale `make editor` references, unpaired `docs/tutorials/05_end_to_end_systems.md`, missing `CHANGELOG.md` and `docs/migrations/` guides for downstream submodule consumers, and no automated architecture/layering gate.

## Decision Outcome

Adopt a repo-wide **v0.2.0** architecture, migration, and self-enforcing governance contract:

### 1. Strict 4-Layer Acyclic Dependency DAG & Nested Sub-Packages

Dependencies flow strictly downward (`Layer N` may only include `Layer <= N`, with explicit intra-layer rules). Nested C++ namespaces match sub-package directories:

* **Layer 0 (Foundation — zero upward deps)**:
  * `include/engine/core/` (`engine::core`): `assert.h`, `base.h`, `clock.h`, `easing.h`, `event_bus.h`, `log.h`, `scene.h`, `timer.h`, `timestep.h`, `version.h`.
  * `include/engine/math/` (`engine::math`): `astar_2d.h`, `math_utils.h`, `matrix4.h`, `random.h`, `spatial_hash.h`, `transform.h`, `vector2.h`, `vector3.h`, `vector4.h`.
  * `include/engine/platform/` (`engine::platform`): `window.h`.
* **Layer 1 (Standalone Subsystems — zero ECS dependencies)**:
  * `include/engine/input/` (`engine::input`): `input.h`, `key_codes.h`, `mouse_button_codes.h`.
  * `include/engine/audio/` (`engine::audio`): `audio_engine.h`.
  * `include/engine/assets/` (`engine::assets`): `asset_manager.h`.
  * `include/engine/ui/` (`engine::ui`): `rect.h`, `ui_context.h`.
  * `include/engine/serialization/` (`engine::serialization`): `project_manifest.h`, `save_state.h`.
  * `include/engine/renderer/` (sub-packaged with nested namespaces):
    * `renderer/hal/` (`engine::renderer::hal`): `buffer.h`, `framebuffer.h`, `render_command.h`, `shader.h`, `texture.h`, `vertex_array.h`.
    * `renderer/draw2d/` (`engine::renderer::draw2d`): `color.h`, `font.h`, `material.h`, `primitive_renderer.h`, `render_queue.h`.
    * `renderer/effects/` (`engine::renderer::effects`): standalone `lighting_2d.h`, `particle_system.h`, `post_processor.h`.
    * `renderer/sprites/` (`engine::renderer::sprites`): `composite_sprite.h`, `composite_sprite_renderer.h`, `socket_rig.h`, `sprite_animation.h`, `texture_atlas.h`, `visual_catalog.h`.
    * `renderer/tilemap/` (`engine::renderer::tilemap`): `tilemap.h`, `tileset.h`, `tileset_loader.h`.
* **Layer 2 (ECS & World Systems)**:
  * `include/engine/ecs/` (`engine::ecs`): core storage/hierarchy/events (`entity.h`, `entity_events.h`, `hierarchy.h`, `registry.h`, `sparse_set.h`), focused component headers (`transform_components.h`, `render_components.h`, `physics_components.h`, `gameplay_components.h`, plus `components.h` umbrella), and ECS systems/wrappers (`animation_system.h`, `camera_2d_system.h`, `lighting_2d_system.h`, `particle_system.h`, `composite_sprite_component.h`, `tilemap_component.h`, `scene_serializer.h`).
  * `include/engine/physics/` (`engine::physics`): `physics_2d.h`.
  * `include/engine/scripting/` (`engine::scripting`): `lua_state.h`, `script_system.h`.
  * `include/engine/debug/` (`engine::debug`): `debug_draw_2d.h`, `dev_console.h`, `stats_overlay.h`.
* **Layer 3 (App Runner)**:
  * `include/engine/app/` (`engine::app`): `application.h`.
* **Umbrella Headers**:
  * Module-level umbrellas: `include/engine/{core,math,platform,input,audio,assets,renderer,ui,serialization,ecs,physics,scripting,debug,app}.h`.
  * Complete top-level umbrella `include/engine/engine.h` (including `font.h`).

### 2. One-Release Deprecation Window (`0.2.x` -> `0.3.0`)

Moved headers (`engine/core/{application,asset_manager}.h`, `engine/renderer/*.h`, `engine/serialization/scene_serializer.h`) and legacy aliases (`engine::renderer::TilemapComponent`, etc.) remain as `[[deprecated]]` forwarding headers and `using` aliases throughout `0.2.x`, with removal scheduled for `0.3.0`.

### 3. Internal Modularity & Static Facade Hardening

* Split `.cpp` hubs exceeding ~450 LOC (`lua_state.cpp`, `physics_2d.cpp`, `tileset_loader.cpp`, `scene_serializer.cpp`) by domain responsibility.
* Relocate `mini_json.{h,cpp}` to `src/engine/internal/` and extract shared GLSL batch shader sources to `src/engine/renderer/internal/batch_shaders.h`.
* Add `const` overloads for `Registry::GetView` and remove all `const_cast` in `physics_2d.cpp` and `debug_draw_2d.cpp`.
* Key `physics_2d` contact caches by `Registry::LifetimeHandle()` (`std::weak_ptr`) instead of raw `const Registry*`.
* Ensure deterministic `Shutdown()`/`Reset()` lifecycles on static facades (`Input`, `AudioEngine`, `AssetManager`, `Log`, `PrimitiveRenderer`, `RenderCommand`).
* Apply consistent `#if defined(ENGINE_ENABLE_GLFW)` / GL guards across all backend `.cpp` files, including `opengl_framebuffer.cpp`.

### 4. Developer-First Documentation & 1:1 Paired Tutorials

* Purge stale `make editor` references, repair/normalize `docs/subsystems/renderer.md`, and sync all subsystem docs with Tier 1 & Tier 2 APIs.
* Add a repo-wide **API Decision Matrix** and **Canonical Frame Loop & Render Pass Ordering** cheat sheet.
* Fold `docs/tutorials/05_end_to_end_systems.md` into `docs/guides/end_to_end_systems_guide.md`.
* Maintain 1:1 paired tutorials (`docs/tutorials/01..08` <-> `demos/tutorials/01..08`, `make tut-01`..`tut-08`, `--frames N`):
  * `01`–`04`: updated to refactored `0.2.0` APIs.
  * `05`: Virtual Resolution & `UIContext`.
  * `06`: `CompositeSprite` & Spatial `AudioEngine`.
  * `07`: `AStarGrid2D` & `SceneSerializer`.
  * `08`: `DebugDraw2D` & `DevConsole`.

### 5. Versioning & Submodule Migration Process

* Bump `CMakeLists.txt` and `src/engine/core/version.cpp` to `0.2.0` (tag `v0.2.0` upon merge).
* Maintain root `CHANGELOG.md` (Keep a Changelog + SemVer) with a machine-friendly `Migration (Breaking)` `Old -> New` table on every release/public API change.
* Maintain `docs/migrations/vX.Y.md` upgrade checklists for breaking/deprecation releases (starting with `docs/migrations/v0.2.md`).
* Add `## Changelog & Migration Impact` to `docs/specs/TEMPLATE.md` and the post-approval orchestrator workflow.

### 6. Self-Enforcing Governance (`make check` & CI)

* Add `scripts/check_architecture.py` (include DAG, vendor header isolation, `using namespace` in headers, `const_cast` ban, raw-pointer static cache heuristics, warn-only LOC thresholds).
* Expand `scripts/check_docs.py` (100% `include/engine/` coverage, stale-token ban including `make editor`, and `CHANGELOG.md` check on `include/engine/` diffs).
* Add `make check` combining `check_architecture.py` and `check_docs.py`, and run it as a hard-failing CI gate in `.github/workflows/ci.yml` alongside `clang-format`, build, and `ctest`.

## Consequences

* **Positive**: Strict one-way layering prevents hidden ECS coupling; downstream submodule agents can migrate deterministically via `CHANGELOG.md` + `docs/migrations/v0.2.md`; CI enforces architecture, const-correctness, and documentation parity automatically.
* **Trade-off**: Nested namespaces (`engine::renderer::hal`, etc.) introduce a one-time migration cost across internal targets and downstream consumers, mitigated by `0.2.x` `[[deprecated]]` forwarding headers and `using` aliases.
* **Superseded / Related**: Extends [ADR 0004](0004-rendering-primitives-and-hardware-abstraction.md), [ADR 0015](0015-header-naming-and-ecs-wrapper-boundaries.md), [ADR 0017](0017-ecs-agnostic-composite-sprites-and-packing-pipeline.md), and [ADR 0018](0018-texture-atlas-layered-queue-and-world-space-materials.md).
