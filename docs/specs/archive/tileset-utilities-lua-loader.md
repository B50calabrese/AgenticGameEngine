---
feature: tileset-utilities-lua-loader
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/renderer/tileset.h
  - include/engine/renderer/tileset_loader.h
  - include/engine/renderer/tilemap.h
  - include/engine/engine.h
  - src/engine/renderer/tileset.cpp
  - src/engine/renderer/tileset_loader.cpp
  - src/engine/renderer/tilemap.cpp
  - CMakeLists.txt
  - tests/tileset_test.cpp
  - tests/CMakeLists.txt
  - docs/adr/0016-tileset-utilities-and-lua-data-loader.md
  - docs/adr/README.md
  - docs/subsystems/renderer.md
  - docs/guides/lua_scripting_reference.md
  - docs/tutorials/04_tilemap_and_lighting.md
  - docs/README.md
  - demos/tutorials/04_tilemap_and_lighting/
  - TASKS.md
---

# Feature Spec: `tileset-utilities-lua-loader`

## Goal & Acceptance Criteria

* **Summary**:
  * Add standalone `engine::renderer::Tileset` utilities (UV calculation with margin/spacing and optional half-texel inset, per-tile metadata, and 4-bit cardinal autotiling) together with a sandboxed `.lua` tileset data/config loader (`engine::renderer::TilesetLoader`) integrated with `AssetManager` and `Tilemap`.
* **Functional Requirements**:
  * [ ] Compute tile UV coordinates (`uv_min`, `uv_max`) by tile index or `(col, row)`, supporting atlas columns/rows, optional pixel margin/spacing, half-texel inset, and tile count/bounds queries.
  * [ ] Store and query per-tile metadata (`name`, `solid`, `collision_layer`, `collision_mask`, `collision_shape`, custom collider offset/size, `tint` color) and 4-bit cardinal autotile rules (`AutotileMask`, `AutotileRule`), plus snapshot-safe `ApplyAutotiling` and `Tilemap::ApplyTileset`.
  * [ ] Load tileset definitions from `.lua` files (`TilesetLoader::LoadFromFile`) or strings (`TilesetLoader::LoadFromString`), supporting returned table or global `tileset` table (`name`, `texture`, `tile_size`, `tile_width`, `tile_height`, `columns`, `rows`, `margin`, `spacing`, `texture_width`, `texture_height`, `half_texel_inset`, `solid_tiles`, `tile_colors`, `tiles`, `autotiles`).
  * [ ] Resolve tileset `.lua` and texture paths via `AssetManager::ResolvePath` and `AssetManager::GetTexture` without exposing Lua C headers in `include/engine/`.
  * [ ] Preserve existing `RenderTilemap` behavior while using `Tilemap::tileset_def` (UVs and per-tile tint/color fallback) when present, with zero per-frame heap allocations.
* **Non-Functional Constraints & Edge Cases**:
  * Sandboxed RAII Lua 5.4 VM (`base`, `math`, `table`, `string` only; no `io`, `os`, `package`) in `src/engine/renderer/tileset_loader.cpp`.
  * Missing files, Lua syntax/runtime errors, non-table results, malformed fields, invalid dimensions/masks, or missing required textures must return `false`, populate `out_error`, and never partially mutate `*out_tileset`.
  * Zero Lua/GLFW/OpenGL/GLAD/ImGui/`miniaudio`/`src/` includes and zero `using namespace` in `include/engine/`.
* **Acceptance Criteria**:
  * [ ] Public headers remain clean and self-contained.
  * [ ] Unit tests in `tests/tileset_test.cpp` cover UV math, margin/spacing/half-texel inset, metadata, autotiling, valid `.lua` loading via `AssetManager`, and failure/no-partial-mutation cases, passing via `make test`.
  * [ ] `make build`, `make test`, and `make format` pass cleanly with zero edits outside `allowed_paths`.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/renderer/tileset.h` — `TileCollisionShape`, `TileMetadata`, `AutotileMask`, `AutotileRule`, `Tileset`.
  * `include/engine/renderer/tileset_loader.h` — `TilesetLoadOptions`, `TilesetLoader`.
  * `include/engine/renderer/tilemap.h` — `Tilemap::tileset_def`, `Tilemap::ApplyTileset(...)`, `ComputeCardinalMask(...)`, `ApplyAutotiling(...)`.
  * `include/engine/engine.h` — Convenience aggregate includes for `tileset.h` and `tileset_loader.h`.
* **Key Types, Signatures & Ownership (RAII)**:
  ```cpp
  namespace engine::renderer {

  enum class TileCollisionShape { kNone = 0, kFullBox, kOneWayTop, kCustomBox };

  struct TileMetadata {
    std::string name;
    bool solid = false;
    std::uint32_t collision_layer = 0x00000001u;
    std::uint32_t collision_mask = 0xFFFFFFFFu;
    TileCollisionShape collision_shape = TileCollisionShape::kFullBox;
    engine::math::Vector2 collider_offset{0.0f, 0.0f};
    engine::math::Vector2 collider_size{0.0f, 0.0f};
    Color tint = Color::White();
    bool has_color = false;
  };

  namespace AutotileMask {
  inline constexpr std::uint8_t kNone = 0u;
  inline constexpr std::uint8_t kNorth = 1u << 0;  // y + 1
  inline constexpr std::uint8_t kEast = 1u << 1;   // x + 1
  inline constexpr std::uint8_t kSouth = 1u << 2;  // y - 1
  inline constexpr std::uint8_t kWest = 1u << 3;   // x - 1
  inline constexpr std::uint8_t kAll = kNorth | kEast | kSouth | kWest;
  }  // namespace AutotileMask

  struct AutotileRule {
    int base_tile = -1;
    int default_tile = -1;
    std::unordered_map<std::uint8_t, int> mask_to_tile;
  };

  struct Tileset {
    // Geometry & UV helpers
    int GetTileCount() const;
    bool IsValidCell(int col, int row) const;
    bool IsValidTile(int tile_id) const;
    bool TileIdToGrid(int tile_id, int* out_col, int* out_row) const;
    int GridToTileId(int col, int row) const;
    bool ComputeTileUV(int tile_id, engine::math::Vector2* out_uv_min,
                       engine::math::Vector2* out_uv_max) const;
    bool ComputeTileUV(int col, int row, engine::math::Vector2* out_uv_min,
                       engine::math::Vector2* out_uv_max) const;

    // Metadata & autotile helpers
    void SetMetadata(int tile_id, const TileMetadata& meta);
    const TileMetadata* TryGetMetadata(int tile_id) const;
    bool IsSolid(int tile_id) const;
    bool GetTileColor(int tile_id, Color* out_color) const;
    void SetAutotileRule(int base_tile, const AutotileRule& rule);
    int ResolveAutotile(int base_tile, std::uint8_t cardinal_mask) const;
  };

  struct TilesetLoadOptions {
    bool load_texture = true;
    bool require_texture = false;
  };

  class TilesetLoader {
   public:
    static bool LoadFromFile(const std::string& path, Tileset* out_tileset,
                             std::string* out_error = nullptr,
                             const TilesetLoadOptions& options = {});
    static bool LoadFromString(const std::string& lua_source, Tileset* out_tileset,
                               std::string* out_error = nullptr,
                               const TilesetLoadOptions& options = {});
  };

  std::uint8_t ComputeCardinalMask(const Tilemap& map, int x, int y, int match_tile_id);
  std::size_t ApplyAutotiling(Tilemap* map, const Tileset& tileset);

  }  // namespace engine::renderer
  ```
  * **Lua Header Isolation**: `lua.h`, `lauxlib.h`, and `lualib.h` are included exclusively inside `src/engine/renderer/tileset_loader.cpp` behind an internal RAII `LuaVmGuard`.
  * **Atomicity**: `TilesetLoader` parses into a temporary `Tileset` and overwrites `*out_tileset` only upon complete success.
  * **Hot-Loop Discipline**: `RenderTilemap` allocates zero heap memory per frame.
* **Build / ADR Impact**:
  * CMake / Makefile changes: Add `src/engine/renderer/tileset.cpp` and `src/engine/renderer/tileset_loader.cpp` to `engine` in `CMakeLists.txt` (compiled with `-Wall -Wextra -Wpedantic`), and add `tileset_test` to `tests/CMakeLists.txt`.
  * ADR: [`docs/adr/0016-tileset-utilities-and-lua-data-loader.md`](../adr/0016-tileset-utilities-and-lua-data-loader.md).

---

## Implementation & Verification Log

* **Files Created / Modified**:
  * `include/engine/renderer/tileset.h` — Added `TileCollisionShape`, `TileMetadata`, `AutotileMask`, `AutotileRule`, and `Tileset` with UV slicing (margin/spacing/half-texel inset), bounds queries, metadata lookups, and autotile resolution.
  * `include/engine/renderer/tileset_loader.h` — Added `TilesetLoadOptions` and `TilesetLoader` (`LoadFromFile`, `LoadFromString`) without exposing Lua headers.
  * `include/engine/renderer/tilemap.h` — Added `Tilemap::tileset_def`, `Tilemap::ApplyTileset(...)`, `ComputeCardinalMask(...)`, and `ApplyAutotiling(...)`.
  * `include/engine/engine.h` — Added `tileset.h` and `tileset_loader.h` convenience includes.
  * `src/engine/renderer/tileset.cpp` — Implemented `Tileset` geometry, UV, metadata, and autotile helpers.
  * `src/engine/renderer/tileset_loader.cpp` — Implemented sandboxed RAII Lua 5.4 VM loader with `AssetManager::ResolvePath` / `GetTexture` resolution and atomic failure semantics.
  * `src/engine/renderer/tilemap.cpp` — Implemented `Tilemap::ApplyTileset`, snapshot-safe `ApplyAutotiling`, `ComputeCardinalMask`, and zero-allocation `Tileset`-aware `RenderTilemap`.
  * `CMakeLists.txt` — Registered `tileset.cpp` and `tileset_loader.cpp` under `engine` (`-Wall -Wextra -Wpedantic`).
  * `tests/tileset_test.cpp`, `tests/CMakeLists.txt` — Added 4 Google Test cases covering UV helpers, margin/spacing/inset, metadata, autotiling, `.lua` loading with `AssetManager`, and failure/no-partial-mutation guarantees.
  * `demos/tutorials/04_tilemap_and_lighting/dungeon_tileset.lua`, `demos/tutorials/04_tilemap_and_lighting/main.cpp`, `docs/tutorials/04_tilemap_and_lighting.md` — Folded Lua tileset loading (`TilesetLoader::LoadFromFile`), `ApplyAutotiling`, and ECS `TilemapComponent` / `TilemapSystem` into Tutorial 04 and its wiki walkthrough.
* **Verification Outputs**:
  * `make format`: `Formatting complete.` + `clang-format --dry-run --Werror` -> exit 0.
  * `make build`: Clean build (zero warnings on `tilemap.cpp`, `tileset.cpp`, `tileset_loader.cpp`).
  * `make test`: `100% tests passed, 0 tests failed out of 112`.
  * `./build/demos/tut_04_tilemap_and_lighting --frames 5`: exit 0 (`Solid tiles: 73 -> Baked colliders: 8`).

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: None.
* **Audit Summary**:
  * Submodule Header Isolation: Zero GLFW, OpenGL/GLAD, Dear ImGui, Lua (`lua.h`/`lauxlib.h`/`lualib.h`), `miniaudio`, or `src/` includes in `include/engine/`; zero `using namespace` in headers.
  * RAII & Hot-Loop Discipline: `LuaVmGuard` cleanly closes the sandboxed Lua state on every exit path; `TilesetLoader` commits `*out_tileset` only after full validation; `RenderTilemap` introduces zero per-frame heap allocations.
  * Style, Build & Tests: `clang-format --dry-run --Werror`, `make build` (`-Wall -Wextra -Wpedantic`), and `make test` (`112/112` passing) all succeeded cleanly; all changes match `allowed_paths`.
