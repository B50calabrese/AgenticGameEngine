# ADR 0008: 2D Materials, Pooled Particles, Greedy Tilemaps, Multi-Row Animation & Miniaudio Mixer

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems & Documentation Agents
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

Milestone 12 ("Indie Visuals, World Building & Real Audio") addresses five core gaps required for shipping polished 2D indie games:
1. **Custom 2D Shader Materials (`REND-06`)**: `PrimitiveRenderer` previously bound a single hardcoded shader, preventing per-sprite visual effects such as hit-flashes, outlines, dissolve transitions, grayscale desaturation, or wave distortion.
2. **2D Particle Effects (`REND-07`)**: Games needed burst and continuous particle effects (impacts, trails, explosions) without per-particle heap allocations or ECS entity churn.
3. **Tilemap World Building (`REND-08`)**: Grid-based 2D levels needed single-batch tileset rendering and minimal physics collision geometry rather than spawning one `BoxCollider2DComponent` per solid tile.
4. **Multi-Row Sprite-Sheet Animation (`REND-10`)**: `SpriteAnimation` was limited to single-row looping strips without completion detection, automatic clip transitions, or ECS event integration.
5. **Cross-Platform Real-Time Audio (`AUD-02`)**: `AudioEngine` previously relied on shelling out to Linux-only `aplay`, lacking cross-platform support, polyphonic mixing, pitch control, and headless CI compatibility.

## Considered Options

* **Material Integration**:
  * *Option A*: Separate unbatched shader pass per sprite. (Rejected: destroys draw-call batching.)
  * *Option B*: Batch-flush material switching (`PrimitiveRenderer::SetMaterial` / `ResetMaterial`) sharing the standard `PrimitiveRenderer` vertex layout. (Chosen.)
* **Particle Storage**:
  * *Option A*: Spawn one ECS entity per particle. (Rejected: excessive `Registry` churn and archetype overhead.)
  * *Option B*: Pre-allocated fixed-capacity `std::vector<Particle>` pool inside `ParticleEmitterComponent` updated by a hierarchy-aware `ParticleSystem`. (Chosen.)
* **Tilemap Collision**:
  * *Option A*: One AABB collider per solid tile. (Rejected: $O(W \times H)$ colliders and internal seam snagging.)
  * *Option B*: Greedy horizontal + vertical rectangle merging (`TilemapSystem::BakeMergedColliders`). (Chosen.)
* **Audio Backend**:
  * *Option A*: Keep platform CLI wrappers (`aplay`/`afplay`/WinMM). (Rejected: high latency, no real-time mixing or pitch.)
  * *Option B*: Embed single-header `miniaudio` (`v0.11.21` via CMake `FetchContent`), strictly private to `src/engine/audio/audio_engine.cpp`, with automatic `ma_backend_null` fallback for headless CI. (Chosen.)

## Decision Outcome

Chosen architecture combines all five cohesive designs:

### 1. `Material2D` & Batch-Flush Switching (`REND-06`)
- `Material2D` (`include/engine/renderer/material.h`) pairs a compiled `Shader` with typed uniform overrides (`SetFloat`, `SetFloat2`, `SetColor`, `SetInt`), binding `u_ViewProjection` and `u_Textures[0..15]` automatically in `Apply()`.
- **Built-in Presets (`MaterialPreset`)**: `Default`, `HitFlash`, `Outline`, `Grayscale`, `Dissolve`, and `WaveDistort`, all sharing `PrimitiveRenderer`'s batched vertex layout.
- **Batch Integration**: `PrimitiveRenderer::SetMaterial(material)` flushes pending geometry only when the material pointer changes, preserving batching across consecutive draws using the same material; `ResetMaterial()` restores the default batch shader.
- **Hot-Reload**: File-backed materials created via `Material2D::CreateFromFragmentFile(...)` track filesystem timestamps and recompile automatically via `ReloadIfModified()`.

### 2. Pooled Zero-Allocation `ParticleEmitterComponent` & `ParticleSystem` (`REND-07`)
- `ParticleEmitterComponent` (`include/engine/renderer/particle_system.h`) pre-allocates a reusable `pool` of `Particle` structs up to `config.max_particles`, supporting both continuous `emit_rate` and on-demand `EmitBurst(count)` with deterministic per-emitter PRNG (`rng_state`).
- `ParticleSystem::Update(registry, dt)` and `ParticleSystem::Render(registry)` operate in zero steady-state allocations and respect `WorldTransform2DComponent` so emitters attached to ECS hierarchies automatically emit from their world position.

### 3. `TilemapComponent` & Greedy AABB Collider Baking (`REND-08`)
- `TilemapComponent` (`include/engine/renderer/tilemap.h`) stores a flat `width * height` tile index grid (`-1` = empty), `solid_tiles` set, optional UV-sliced `tileset` texture (`tileset_columns` $\times$ `tileset_rows`), and per-tile `tile_colors` fallback.
- `TilemapSystem::Render` submits all non-empty tiles in a single `PrimitiveRenderer` batch.
- `TilemapSystem::BakeMergedColliders(map, origin)` runs a greedy horizontal + vertical merge pass over solid tiles to emit minimal world-space `TileColliderRect` AABBs, reducing collider counts and eliminating tile-seam snagging.

### 4. Multi-Row `SpriteAnimation` & `AnimationSystem` (`REND-10`)
- `SpriteAnimation` (`include/engine/renderer/sprite_animation.h`) adds `row`, `total_rows`, `finished`, `just_finished`, and `next_clip` for multi-row sprite sheets and non-looping clips.
- `AnimationSystem` (`include/engine/ecs/animation_system.h`) provides `PlayClip(registry, entity, clip_name, force_restart)`, `GetCurrentClip`, and `Update(registry, dt)`. When a non-looping clip finishes, `AnimationSystem::Update` emits `"anim_finished"` (payload = finished clip name) on `registry.Events()` and automatically transitions to `next_clip` if configured.

### 5. Private `miniaudio` Mixer Backend (`AUD-02`)
- `AudioEngine` (`include/engine/audio/audio_engine.h`) replaces Linux-only `aplay` with **`miniaudio` `v0.11.21`** fetched via CMake `FetchContent`.
- `miniaudio.h` is **strictly private** to `src/engine/audio/audio_engine.cpp`—zero third-party audio headers leak into `include/engine/`.
- Supports polyphonic SFX mixing with per-play `volume` and `pitch` (`PlaySfx(handle, volume, pitch)`), looping music streaming with live `SetMusicVolume`, master volume control, and `GetActiveVoiceCount()`.
- When no hardware audio device is available (e.g. headless Linux CI containers), `AudioEngine::Initialize()` automatically falls back to `ma_backend_null` (`IsUsingNullBackend() == true`) so all audio APIs and tests execute deterministically without failing.

### Consequences

* **Positive**:
  * Enables rich 2D indie visual polish (shaders, particles, tilemaps, state-driven sprite animation) while preserving batched rendering and zero-allocation hot paths.
  * Cross-platform real-time audio across Linux, macOS, and Windows with zero public header leakage and reliable headless CI execution.
* **Negative**:
  * Frequent `SetMaterial` switches within a frame trigger additional batch flushes; callers should group draws by material where practical.
  * Adds `miniaudio` (`v0.11.21`) as a CMake `FetchContent` dependency.
* **Compliance**:
  * Verified by unit tests (`tests/renderer_test.cpp`, `tests/ecs_test.cpp`, `tests/lua_test.cpp`, `tests/audio_serialization_test.cpp`) and the interactive Milestone 12 demo `make m12-demo` (`./build/demos/m12_demo --frames 10`).
