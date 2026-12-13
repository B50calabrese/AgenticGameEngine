# 0016: Tileset Utilities & Sandboxed Lua Data Loader

* **Status**: Accepted
* **Date**: 2026-12-10
* **Author(s)**: Systems Agent
* **Deciders**: Engine Architecture Review

## Context and Problem Statement

`engine::renderer::Tilemap` previously computed UV rectangles inline assuming a tight uniform grid (`margin == 0`, `spacing == 0`, no half-texel inset) and stored only raw `solid_tiles` sets and `tile_colors` maps. Games and tools also need reusable tileset metadata (collision shapes/layers/masks, names, tints, 4-bit cardinal autotile rules) and a data-driven way to author tileset definitions in `.lua` configuration scripts without leaking Lua C headers into `include/engine/`.

## Considered Options

* **Option 1: Add Lua loading inside `engine::scripting::LuaState` with direct writes into `Tilemap`**
  * *Pros*: Reuses an existing runtime scripting VM.
  * *Cons*: Couples renderer data authoring to active entity scripting state (`ScriptSystem` / `Registry`), risks polluting global script state or mutating partial structs on parse errors, and forces `Tilemap` consumers to instantiate a full gameplay VM.
* **Option 2: Separate standalone `engine::renderer::Tileset` value type and private sandboxed `TilesetLoader` (`include/engine/renderer/tileset.h`, `tileset_loader.h`)**
  * *Pros*: Keeps Lua 5.4 C headers (`lua.h`, `lauxlib.h`, `lualib.h`) strictly private in `src/engine/renderer/tileset_loader.cpp`; uses a short-lived RAII sandboxed Lua VM (`base`, `math`, `table`, `string` only — no `io`/`os`/`package`); resolves asset paths and textures cleanly through `AssetManager`; guarantees atomic no-partial-mutation failure semantics; and integrates cleanly with `Tilemap::ApplyTileset()` and `RenderTilemap()`.
  * *Cons*: Adds a dedicated parser translation unit linked privately to `lua_static`.

## Decision Outcome

Chosen option: **Option 2 — Standalone `engine::renderer::Tileset` Value Type & Sandboxed `TilesetLoader`**, because it maintains strict submodule public header isolation, prevents side effects or state leaks during `.lua` data loading, and keeps `Tileset` reusable across standalone grids, ECS `TilemapComponent`, and offline tests.

### Consequences

* **Positive**:
  * Zero Lua/GLFW/GLAD/ImGui includes in `include/engine/renderer/tileset.h` and `tileset_loader.h`.
  * Pixel-accurate UV computation supporting margin, spacing, custom `texture_width`/`texture_height`, and optional half-texel inset to reduce atlas bleeding.
  * Per-tile metadata (`TileMetadata`) and 4-bit cardinal autotile rules (`AutotileMask`, `AutotileRule`, snapshot-based `ApplyAutotiling`) cleanly extend `Tilemap` without breaking existing grid code.
  * Sandboxed Lua loader atomically swaps `Tileset` only after full validation.
* **Negative**:
  * Existing `Tilemap` code without a `Tileset` continues using the legacy tight-grid path unless `ApplyTileset()` or `tileset_def` is set.
* **Compliance**:
  * Verified by `tests/tileset_test.cpp`, zero vendor header leakage checks on `include/engine/`, and `-Wall -Wextra -Wpedantic` compilation.
