# Changelog

All notable changes to **AgenticGameEngine** are documented in this file.
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and [Semantic Versioning](https://semver.org/).

> Downstream game repositories updating the git submodule should also consult the versioned migration checklist in [`docs/migrations/`](docs/migrations/v0.2.md).

---

## [Unreleased]

### Added
* **Minimal Opt-In 2.5D Extension (`engine::renderer::render25d`, `include/engine/render25d.h`)**:
  * `Camera3D` (`include/engine/renderer/render25d/camera_3d.h`): decoupled right-handed perspective camera (radians, pitch clamped to `±89°`, `GetForward`, `GetRight`, `GetUp`, `GetFlatForward`, `GetViewMatrix`, `GetProjectionMatrix`, `GetViewProjectionMatrix`).
  * `StaticMesh3D` (`include/engine/renderer/render25d/static_mesh_3d.h`): move-only RAII static geometry builder (`Vertex3D`, `FogConfig`, `SubmeshSpan`, `AddQuad` CCW / `AddTriangle`, `Upload`, `Draw`) batching interleaved submissions by texture.
  * `BillboardRenderer` (`include/engine/renderer/render25d/billboard_renderer.h`): move-only batched billboard renderer with `BillboardMode::kCylindrical` and `BillboardMode::kSpherical`, `ComputeBillboardCorners` helper, opaque/cutout + back-to-front translucent passes, and 2D-clean GL state restoration on `End()`.
* **Core Plumbing Hooks (zero breaking changes)**:
  * `Window::SetMouseCaptured(bool)` / `Window::IsMouseCaptured() const` (defaulted virtuals) with `GLFW_CURSOR_DISABLED`, `GLFW_RAW_MOUSE_MOTION`, and `GLFW_DEPTH_BITS = 24` in `GlfwWindow`.
  * `Input::SetMouseCaptured`, `Input::IsMouseCaptured`, `Input::GetMouseDelta`, `Input::OnCursorPosition`, and `Input::ResetMouseDeltaTracking` (suppressing cursor-warp spikes on capture toggle).
  * `RenderCommand::SetDepthTest`, `SetDepthMask`, `SetCullFace`, `IsDepthTestEnabled`, `IsDepthMaskEnabled`, `IsCullFaceEnabled`, `ScopedDepthCullState` RAII guard, and defaulted `index_offset = 0` parameter on `RenderCommand::DrawIndexed`. Depth testing remains OFF by default.
* **2.5D Sandbox Demo & Tests**:
  * `demos/tech/fps_25d_sandbox/main.cpp` (`tech_fps_25d_sandbox`, `make tech-fps-25d`, supports `--frames N`).
  * `tests/render25d_test.cpp` (`render25d_test`) covering `Camera3D`, `StaticMesh3D`, `ComputeBillboardCorners`, `BillboardRenderer` state restoration, and live OpenGL smoke test.
* **v0.2.x Runtime & Doc Hardening**:
  * `PostProcessor::EndSceneAndPresent(target_x, target_y, target_width, target_height)` to preserve `ScaleMode` letterboxing outside the target viewport (2-arg overload forwards to `(0, 0, w, h)`).
  * `UIContext::BeginFrame(const engine::math::Vector2& mouse_pos)` polling `MouseButton::Left` automatically (internal demos migrated).
  * `LuaState::BindSaveState(SaveState*)`, `LuaState::GetSaveState()`, and `LuaState::GetBridgeSaveState(lua_State*)` providing isolated per-VM `SaveState` storage.
* **v0.2.x Token-Budget & Context Kit**:
  * Auto-generated compact client API digest `AGENT_API.md` (~13 KB) and machine-readable `api_manifest.json` via stdlib-only `scripts/gen_api_digest.py` (`--check` wired into `make check`).
  * Downstream consumer contract `CONSUMER_AGENTS.md` (~2 KB).
  * Task-scoped context packer `scripts/pack_context.py` (`make context SCOPE=<scope> [MAX_BYTES=<N>]`).
  * Stdlib-only `tools/age_cli/age_tool.py check-consumer` (`--json` / `--strict`) catching deprecated forwarding headers, `RenderLightmap` inside `PostProcessor::BeginScene()`, raw `GetMousePosition()` in `UIContext::BeginFrame()`, and `DestroyEntity()` inside `View::Each`.
  * CMake opt-out flag `ENGINE_DISABLE_DEPRECATED_SHIMS` (default `OFF`) guarding all 27 `@deprecated-forwarding-header` shims.

### Changed
* Reused static scratch vectors in `TransformHierarchySystem::Update()` (iterating intrusive `HierarchyComponent` `last_child` / `prev_sibling` links directly instead of calling `Hierarchy::GetChildren()`) and `AnimationSystem::Update()` to avoid per-frame heap allocations.
* Archived 21 completed specs into `docs/specs/archive/` (updated `scripts/check_docs.py` and `scripts/check_spec_gate.sh`) and deduplicated the `0.1.0` migration table in `docs/migrations/v0.2.md` to reference `CHANGELOG.md`.

### Deprecated
* `UIContext::BeginFrame(float viewport_height)` -> use `UIContext::BeginFrame(const engine::math::Vector2& mouse_pos)` with `Application::GetVirtualMousePosition()` or `Input::GetMousePositionBottomLeft()`.

### Fixed
* Cleared existing `entity_listeners` (`engine.on_self`, unsubscribing from `Registry::Events()`) and entity-owned timers (`engine.after` / `engine.every`) in `LuaState::CreateOrResetEntityEnv()` on hot-reload before re-executing the script and `on_create()`.
* Removed function-local static `SaveState` in `src/engine/scripting/lua_bindings_world.cpp` so multiple `LuaState` VMs no longer share mutable save state.
* Synced legacy `0.1.0` header paths in `docs/subsystems/core.md`, `docs/subsystems/audio_serialization.md`, `docs/subsystems/renderer.md`, `docs/guides/end_to_end_systems_guide.md`, and `docs/guides/visuals_audio_physics_guide.md`, and documented `engine::renderer::render25d` in `docs/architecture/overview.md` and `docs/subsystems/renderer.md`.

---

## [0.2.0] - 2026-12-20

Repo-wide architecture refactor establishing a strict 4-layer acyclic dependency DAG, nested renderer sub-packages, focused translation units, const-correctness, hardened static facades, 1:1 paired runnable tutorials (`01`–`08`), and self-enforcing CI governance ([ADR 0019](docs/adr/0019-repo-wide-package-layering-versioning-and-governance.md)).

### Added
* **Module Umbrella Headers**: `include/engine/{core,math,platform,input,audio,assets,renderer,ui,serialization,ecs,physics,scripting,debug,app}.h` (all included in DAG order by `include/engine/engine.h`, which now also includes `font.h`).
* **Split ECS Component Headers**: `include/engine/ecs/{transform_components,sprite_component,physics_components,gameplay_components}.h` (with `components.h` retained as an umbrella).
* **ECS System Adapters**: `include/engine/ecs/camera_2d_system.h`, `include/engine/ecs/lighting_2d_system.{h,cpp}` (`Lighting2DSystem::RenderLightmap`), `include/engine/ecs/particle_system.h`, and `include/engine/ecs/scene_serializer.h`.
* **Const-Correct ECS Views**: `Registry::ConstView<Ts...>` and `Registry::GetView<Ts...>() const`.
* **Static Facade Lifecycles**: `Input::Reset()`, `RenderCommand::Shutdown()`, `AssetManager::Shutdown()`, and `Log::Reset()`.
* **Internal Shared Utilities**: `src/engine/internal/mini_json.{h,cpp}` (`engine::internal`) and `src/engine/renderer/internal/batch_shaders.h` (`kBatchVertexShaderSrc`).
* **Developer Guides & Paired Tutorials (`01`–`08`)**:
  * `docs/guides/api_decision_matrix.md` and `docs/guides/frame_loop_and_render_passes.md`.
  * `docs/guides/end_to_end_systems_guide.md` (folded from old `docs/tutorials/05_end_to_end_systems.md`).
  * 4 new 1:1 paired runnable tutorials (`make tut-05`..`tut-08`, `--frames N`):
    * `05`: Virtual Resolution & `UIContext`
    * `06`: `CompositeSprite` & Spatial `AudioEngine`
    * `07`: `AStarGrid2D` & `SceneSerializer`
    * `08`: `DebugDraw2D` & `DevConsole`
* **Automated Governance (`make check`)**: `scripts/check_architecture.py` (4-layer DAG, vendor isolation, `using namespace`, `const_cast`, raw-pointer static cache, warn-only 500-LOC threshold) and strict-by-default `scripts/check_docs.py` (100% `include/engine/` doc coverage, stale token ban including `make editor`, `CHANGELOG.md` diff gate on `include/engine/` changes).
* **Versioning & Migration Tooling**: Root `CHANGELOG.md`, `docs/migrations/v0.2.md`, and `## Changelog & Migration Impact` in `docs/specs/TEMPLATE.md`.

### Changed
* **4-Layer Acyclic DAG & Nested Renderer Sub-Packages**: Separated Layer 0 (`core/`, `math/`, `platform/`), Layer 1 (`input/`, `audio/`, `assets/`, `ui/`, `serialization/`, `renderer/{hal,draw2d,effects,sprites,tilemap}/`), Layer 2 (`ecs/`, `physics/`, `scripting/`, `debug/`), and Layer 3 (`app/`).
* **Split Overgrown `.cpp` Hubs**:
  * `lua_state.cpp` (1,344 LOC) -> `lua_state.cpp` + `lua_bindings_world.cpp` + `lua_bindings_events.cpp` + `lua_state_internal.h`.
  * `physics_2d.cpp` (795 LOC) -> `physics_2d.cpp` + `physics_2d_narrowphase.cpp` + `physics_2d_queries.cpp` + `physics_2d_internal.h`.
  * `tileset_loader.cpp` (751 LOC) -> `tileset_loader.cpp` + `tileset_loader_parse.cpp` + `tileset_loader_internal.h`.
  * `scene_serializer.cpp` (670 LOC) -> `scene_serializer.cpp` + `scene_serializer_read.cpp` + `scene_serializer_internal.h`.
* **ADR Renumbering**: Duplicate ADR `0017-ecs-agnostic-composite-sprites-and-packing-pipeline.md` renumbered to `0018-...` (aligned with PR #24 on `main`).
* **Version Bump**: `CMakeLists.txt` and `src/engine/core/version.cpp` bumped from `0.1.0` to `0.2.0`.

### Deprecated
* Old flat forwarding headers under `include/engine/core/{application,asset_manager}.h`, `include/engine/serialization/scene_serializer.h`, and `include/engine/renderer/*.h` are retained with `// @deprecated-forwarding-header` and `[[deprecated]]` aliases for `0.2.x` and scheduled for removal in `0.3.0`.
* `engine::renderer::tilemap::TilemapComponent` (use `Tilemap` or `engine::ecs::TilemapComponent`) and `engine::ui::AnchorRect` (use `engine::ui::ComputeAnchoredRect`) are marked `[[deprecated]]` for removal in `0.3.0`.

### Fixed
* Eliminated all 5 `const_cast` sites in `src/engine/debug/debug_draw_2d.cpp` and `src/engine/physics/physics_2d.cpp`.
* Replaced raw `const Registry*` static contact cache in `physics_2d.cpp` with `Registry::LifetimeHandle()` (`std::weak_ptr`) and automatic expired-entry pruning.
* Guarded `src/engine/renderer/opengl_framebuffer.cpp` with `#if defined(ENGINE_ENABLE_OPENGL) || defined(ENGINE_ENABLE_GLFW)`.
* Fixed missing `engine/renderer/draw2d/font.h` in `include/engine/engine.h`.
* Fixed broken `target_link_libraries(composite_sprite_test` syntax in `tests/CMakeLists.txt`.
* Purged all stale `make editor` references across `docs/` and `demos/README.md`.

### Migration (Breaking)

> **Important for `#include <engine/engine.h>` consumers**: The top-level umbrella `engine/engine.h` includes the **canonical `0.2.0` headers** (not the deprecated forwarding shims). Update namespaces using the table below or consult [`docs/migrations/v0.2.md`](docs/migrations/v0.2.md).

| Old Header / Symbol (`0.1.0`) | New Header / Symbol (`0.2.0`) | Notes |
| :--- | :--- | :--- |
| `engine/core/application.h` | `engine/app/application.h` | Forwarding header kept in `0.2.x` |
| `engine::core::{Application,AppConfig,ScaleMode,ViewportRect}` | `engine::app::{Application,AppConfig,ScaleMode,ViewportRect}` | Layer 3 |
| `engine/core/asset_manager.h` | `engine/assets/asset_manager.h` | Forwarding header kept in `0.2.x` |
| `engine::core::AssetManager` | `engine::assets::AssetManager` | Layer 1 |
| `engine/serialization/scene_serializer.h` | `engine/ecs/scene_serializer.h` | Forwarding header kept in `0.2.x` |
| `engine::serialization::SceneSerializer` | `engine::ecs::SceneSerializer` | Layer 2 (`SaveState` & `ProjectManifest` stay in `engine::serialization`) |
| `engine/renderer/camera_2d.h` | `engine/ecs/camera_2d_system.h` | Forwarding header kept in `0.2.x` |
| `engine::renderer::{Camera2DComponent,CameraBounds2D,Camera2DSystem}` | `engine::ecs::{Camera2DComponent,CameraBounds2D,Camera2DSystem}` | Layer 2 |
| `engine/renderer/lighting_2d.h` | `engine/renderer/effects/lighting_2d.h` + `engine/ecs/lighting_2d_system.h` | Split L1 renderer vs L2 ECS |
| `engine::renderer::{LightRenderer2D,PointLight2D,EvaluateLightAttenuation,EvaluateLightingAtPoint}` | `engine::renderer::effects::*` | Layer 1 |
| `engine::renderer::{PointLight2DComponent,CollectLights}` | `engine::ecs::{PointLight2DComponent,CollectLights}` | Layer 2 |
| `LightRenderer2D::RenderLightmap(vp, registry)` | `engine::ecs::Lighting2DSystem::RenderLightmap(lr, vp, registry)` | Method moved to Layer 2 adapter |
| `engine/renderer/particle_system.h` | `engine/renderer/effects/particle_system.h` + `engine/ecs/particle_system.h` | Split L1 data vs L2 ECS |
| `engine::renderer::{Particle,ParticleEmitterConfig}` | `engine::renderer::effects::*` | Layer 1 |
| `engine::renderer::{ParticleEmitterComponent,ParticleSystem}` | `engine::ecs::{ParticleEmitterComponent,ParticleSystem}` | Layer 2 |
| `engine/renderer/{buffer,framebuffer,render_command,shader,texture,vertex_array}.h` | `engine/renderer/hal/*.h` | `engine::renderer::hal::*` |
| `engine/renderer/{color,font,material,primitive_renderer,render_queue}.h` | `engine/renderer/draw2d/*.h` | `engine::renderer::draw2d::*` |
| `engine/renderer/post_processor.h` | `engine/renderer/effects/post_processor.h` | `engine::renderer::effects::*` |
| `engine/renderer/{composite_sprite,composite_sprite_renderer,socket_rig,sprite_animation,texture_atlas,visual_catalog}.h` | `engine/renderer/sprites/*.h` | `engine::renderer::sprites::*` |
| `engine/renderer/{tilemap,tileset,tileset_loader}.h` | `engine/renderer/tilemap/*.h` | `engine::renderer::tilemap::*` |
| `engine::renderer::TilemapComponent` | `engine::renderer::tilemap::Tilemap` or `engine::ecs::TilemapComponent` | `[[deprecated]]` alias in `0.2.x` |
| `engine::ui::AnchorRect` | `engine::ui::ComputeAnchoredRect` | `[[deprecated]]` alias in `0.2.x` |

---

## [0.1.0] - 2026-12-19

Initial submodule-ready release baseline covering Core, Math, Platform (GLFW), Input, Audio (`miniaudio`), SparseSet ECS + Hierarchy + EntityEvents, Physics2D + spatial queries + `AStarGrid2D`, Lua 5.4 scripting, Renderer (batching, `RenderQueue`, `Framebuffer`, `Material2D`, `LightRenderer2D`, `PostProcessor`, `Tilemap`, `TilesetLoader`, `CompositeSprite`), `UIContext`, `DebugDraw2D`/`DevConsole`/`StatsOverlay`, `SaveState`/`ProjectManifest`/`SceneSerializer`, and Python tooling (`tools/age_cli/`, `tools/sprite_pipeline/`).
