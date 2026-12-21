# 0018: Texture Atlas, Layered Render Queue, and World-Space Materials

* **Status**: Accepted
* **Date**: 2026-12-14
* **Author(s)**: Systems Agent
* **Deciders**: Engine Architecture Review

## Context and Problem Statement

Building cohesive 2D worlds (multi-layer terrain, shoreline foam, swaying canopy/foliage, ambient/macro shading across tile seams, and additive light/fx passes) requires primitives beyond unlayered Z-only sorting and isolated sprite draws:
1. Deterministic stateless 2D hashes and smooth value noise for procedural surface/prop variation.
2. Named sprite atlas lookups (`TextureAtlas` + `SpriteRegion`) converting top-left pixel coordinates cleanly into bottom-left OpenGL UVs without coupling renderer headers to JSON or Lua parsers.
3. Explicit `BlendMode` flushing and opt-in viewport AABB culling inside `PrimitiveRenderer` with zero per-frame heap allocations.
4. World-space shader coordinates (`v_WorldPos`) and bound auxiliary material textures (`u_AuxTexture0`, `u_AuxTexture1`) alongside dynamic batch textures without unit collisions.
5. Explicit layer bands and `(material, blend_mode)` batching inside `RenderQueue` while preserving backward compatibility for existing callers.

## Considered Options

* **Option 1: Ad-hoc game-side shader uniforms, raw UV math, and separate draw loops**
  * *Pros*: Requires no changes to `PrimitiveRenderer`, `Material2D`, or `RenderQueue`.
  * *Cons*: Every game/demo reimplements top-left pixel-to-UV math and off-screen quad rejection; multi-layer scenes cannot sort globally across `BlendMode::kAdditive`/`kAlpha` and custom `Material2D` materials; and custom shaders risk overwriting `u_Textures[0..15]` when binding noise or mask textures.
* **Option 2: Engine-level primitives (`spatial_hash.h`, `TextureAtlas`, batcher `BlendMode`/culling, reserved aux units `14..15`, and `(layer, z_index)` `RenderQueue`)**
  * *Pros*: Keeps data loading (JSON/Lua) outside `include/engine/renderer/`, reserves GPU texture units `14` and `15` deterministically for `Material2D` auxiliary samplers (`0..13` for batch textures when aux textures are bound), provides opt-in zero-allocation AABB culling, and merges layer ordering + state batching into a single `RenderQueue::Flush()`.
  * *Cons*: Reduces maximum unique batch textures per draw call from `16` to `14` whenever an active `Material2D` binds an auxiliary texture.

## Decision Outcome

Chosen option: **Option 2 — Engine-Level World-Rendering Primitives & Reserved Aux Texture Slots**, because it preserves full submodule isolation, imposes zero overhead when features are unused (culling is opt-in; dynamic slot cap stays `16` unless `HasAuxTextures()` is true; existing `RenderQueue` submissions default to `layer = 0`, `BlendMode::kAlpha`, `material = nullptr`), and provides deterministic primitives across C++ and Lua workflows.

### Consequences

* **Positive**:
  * Header-only `engine::math::spatial_hash.h` gives reproducible `Hash2D`, `Hash2DFloat01`, and quintic `ValueNoise2D` across compilers and platforms.
  * `TextureAtlas` supports normalized UVs or pixel rects with `stbi_set_flip_vertically_on_load(1)` awareness and optional half-texel inset.
  * `PrimitiveRenderer::SetBlendMode` flushes only on actual state transitions and resets to `BlendMode::kAlpha` at `EndBatch()`.
  * `Material2D::SetAuxTexture` (`0..1` -> units `14..15`) unlocks world-space macro-noise, canopy shadow masks, UV scrolling, and anchored foliage sway presets cleanly.
  * `RenderQueue::Flush()` uses `std::stable_sort` on `(layer, z_index)` and switches `Material2D` / `BlendMode` only when state changes, eliminating manual multi-pass queue management.
* **Negative**:
  * Shaders binding auxiliary samplers via `SetAuxTexture` must stay within 14 unique batch textures (`u_Textures[0..13]`) before auto-flushing.
* **Compliance**:
  * Enforced via `tests/world_rendering_test.cpp`, `-Wall -Wextra -Wpedantic`, zero vendor headers/`using namespace` in `include/engine/`, and `./scripts/check_spec_gate.sh`.
