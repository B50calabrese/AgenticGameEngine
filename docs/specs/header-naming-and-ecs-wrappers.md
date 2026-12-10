---
feature: header-naming-and-ecs-wrappers
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/engine.h
  - include/engine/renderer/tilemap.h
  - include/engine/ecs/tilemap_component.h
  - include/engine/ecs/render_components.h
  - include/engine/ui/rect.h
  - src/engine/renderer/tilemap.cpp
  - src/engine/ecs/tilemap_component.cpp
  - CMakeLists.txt
  - tests/m12_test.cpp
  - tests/ui_test.cpp
  - tests/tilemap_ecs_test.cpp
  - tests/CMakeLists.txt
  - docs/adr/
  - docs/subsystems/
  - docs/README.md
  - README.md
  - TASKS.md
---

# Feature Spec: `header-naming-and-ecs-wrappers`

## Goal & Acceptance Criteria

* **Summary**:
  * Audit `include/engine/` for `*Component` / `*System` / helper naming mismatches, separate standalone data types and free helpers from true `engine::ecs::Registry`-backed components and systems, and add clean ECS wrappers (`engine::ecs::TilemapComponent` + `engine::ecs::TilemapSystem`) and `engine::ecs` forwarding aliases (`render_components.h`).
* **Audit Findings (`include/engine/`)**:
  * `renderer/tilemap.h`: `TilemapComponent` was a standalone value struct (no `Registry` attachment) and `TilemapSystem` did not operate on `Registry&`. Rename to `Tilemap` (with compatibility alias `using TilemapComponent = Tilemap;`), add `InBounds`, `Fill`, `Clear`, `TryGetTile`, `WorldToTile`, `TileToWorld`, `GetWorldSize`, plus standalone free helpers `BakeTilemapColliders` and `RenderTilemap`, and introduce a true ECS `engine::ecs::TilemapComponent` + `engine::ecs::TilemapSystem` (`include/engine/ecs/tilemap_component.h`).
  * `ui/rect.h`: `AnchorRect(...)` is a free function whose name reads like a type; add verb-prefixed `ComputeAnchoredRect(...)` and forward `AnchorRect(...)` to it for backwards compatibility.
  * `renderer/particle_system.h`, `renderer/camera_2d.h`, `renderer/lighting_2d.h`: True ECS components/systems (`ParticleEmitterComponent`/`ParticleSystem`, `Camera2DComponent`/`Camera2DSystem`, `PointLight2DComponent`) live in `namespace engine::renderer`; provide explicit type-alias forwarding in `include/engine/ecs/render_components.h` without `using namespace` or breaking renderer ownership.
  * `core/scene.h` (`Scene` / `SceneManager`), `serialization/scene_serializer.h` (`SceneSerializer`), `ecs/components.h`, `ecs/hierarchy.h`: Already cleanly named and separated.
* **Functional Requirements**:
  * [ ] `engine::renderer::Tilemap` provides `InBounds`, `Resize`, `Fill`, `Clear`, `SetTile`, `GetTile`, `TryGetTile`, `IsSolid`, `WorldToTile`, `TileToWorld`, and `GetWorldSize`, plus free helpers `BakeTilemapColliders` and `RenderTilemap` (retaining `TilemapComponent` / `TilemapSystem` compatibility in `engine::renderer`).
  * [ ] `engine::ecs::TilemapComponent` + `engine::ecs::TilemapSystem` (`Render`, `SyncColliders`, `SyncAllDirtyColliders`, `ClearColliders`) attach a `Tilemap` to ECS entities with `Transform2DComponent` / `WorldTransform2DComponent` and manage static `BoxCollider2DComponent` collider entities.
  * [ ] `include/engine/ecs/render_components.h` exposes `Camera2DComponent`, `Camera2DSystem`, `ParticleEmitterComponent`, `ParticleSystem`, and `PointLight2DComponent` in `namespace engine::ecs` via explicit `using` declarations.
  * [ ] `engine::ui::ComputeAnchoredRect` is introduced in `include/engine/ui/rect.h`, with `AnchorRect` forwarding to it.
* **Non-Functional Constraints & Edge Cases**:
  * Zero GLFW, OpenGL/GLAD, Dear ImGui, Lua, `miniaudio`, or `src/` includes in `include/engine/`.
  * Zero `using namespace` directives in any header.
  * `WorldToTile` guards `tile_size <= 0.0f` and null output pointers (`out_x`, `out_y`).
  * `engine::ecs::TilemapSystem::Render` performs zero per-frame heap allocations; `SyncColliders` safely destroys prior collider entities (`IsAlive` + `QueueDestroy` + `FlushDestroyed`) before spawning replacements.
* **Acceptance Criteria**:
  * [ ] Public headers remain free of backend header leakage and `using namespace`.
  * [ ] ADR 0015 added in `docs/adr/` and indexed in `docs/adr/README.md`.
  * [ ] Unit tests in `tests/tilemap_ecs_test.cpp` (and existing suite) pass via `make test`.
  * [ ] `make format`, `make build`, `make test`, and `./scripts/check_spec_gate.sh` pass cleanly.

---

## Architecture & Public API Contract

*(Locked by `systems`.)*

* **Subsystem & Header Surface**:
  * `include/engine/renderer/tilemap.h` (`Tilemap`, `BakeTilemapColliders`, `RenderTilemap`, compatibility `TilemapComponent` / `TilemapSystem`)
  * `include/engine/ecs/tilemap_component.h` (`engine::ecs::TilemapComponent`, `engine::ecs::TilemapSystem`)
  * `include/engine/ecs/render_components.h` (explicit `using` aliases in `namespace engine::ecs`)
  * `include/engine/ui/rect.h` (`ComputeAnchoredRect`, forwarding `AnchorRect`)
  * `include/engine/engine.h` (includes `ecs/tilemap_component.h` and `ecs/render_components.h`)
* **Key Types, Signatures & Ownership (RAII)**:
  ```cpp
  namespace engine::renderer {
  struct Tilemap {
    // Grid storage, solid_tiles, tileset/tile_colors
    bool InBounds(int x, int y) const;
    void Resize(int new_width, int new_height, int fill_tile = -1);
    void Fill(int tile_id);
    void Clear();
    void SetTile(int x, int y, int tile_id);
    int GetTile(int x, int y) const;
    bool TryGetTile(int x, int y, int* out_tile) const;
    bool IsSolid(int x, int y) const;
    bool WorldToTile(const engine::math::Vector2& world_pos, const engine::math::Vector2& origin,
                     int* out_x, int* out_y) const;
    engine::math::Vector2 TileToWorld(int x, int y,
                                      const engine::math::Vector2& origin = {0.0f, 0.0f}) const;
    engine::math::Vector2 GetWorldSize() const;
  };
  using TilemapComponent = Tilemap;
  std::vector<TileColliderRect> BakeTilemapColliders(
      const Tilemap& map, const engine::math::Vector2& origin = {0.0f, 0.0f});
  void RenderTilemap(const Tilemap& map, const engine::math::Vector2& origin = {0.0f, 0.0f});
  }  // namespace engine::renderer

  namespace engine::ecs {
  struct TilemapComponent {
    engine::renderer::Tilemap map;
    engine::math::Vector2 offset{0.0f, 0.0f};
    std::uint32_t collider_layer = 0x00000001u;
    std::uint32_t collider_mask = 0xFFFFFFFFu;
    std::vector<EntityId> baked_collider_entities;
    bool colliders_dirty = true;
    bool visible = true;
  };

  class TilemapSystem {
   public:
    static void Render(Registry& registry);
    static std::size_t SyncColliders(Registry& registry, EntityId tilemap_entity);
    static std::size_t SyncAllDirtyColliders(Registry& registry);
    static void ClearColliders(Registry& registry, EntityId tilemap_entity);
  };
  }  // namespace engine::ecs
  ```
* **Build / ADR Impact**:
  * CMake / Makefile changes: Added `src/engine/ecs/tilemap_component.cpp` to `CMakeLists.txt` (`engine` static library).
  * ADR: `docs/adr/0015-header-naming-and-ecs-wrapper-boundaries.md` (indexed in `docs/adr/README.md`).

---

## Implementation & Verification Log

* **Files Modified**:
  * `include/engine/renderer/tilemap.h`, `src/engine/renderer/tilemap.cpp` — Renamed standalone `Tilemap` with `InBounds`, `Fill`, `Clear`, `TryGetTile`, `WorldToTile`, `TileToWorld`, `GetWorldSize`, `BakeTilemapColliders`, and `RenderTilemap` (retaining `TilemapComponent` / `TilemapSystem` compatibility aliases).
  * `include/engine/ecs/tilemap_component.h`, `src/engine/ecs/tilemap_component.cpp` — Added `engine::ecs::TilemapComponent` and `engine::ecs::TilemapSystem` (`Render`, `SyncColliders`, `SyncAllDirtyColliders`, `ClearColliders`).
  * `include/engine/ecs/render_components.h`, `include/engine/engine.h`, `CMakeLists.txt` — Added `engine::ecs` explicit `using` forwarding aliases for `Camera2DComponent`, `Camera2DSystem`, `ParticleEmitterComponent`, `ParticleSystem`, `PointLight2DComponent`, and wired new header/source files.
  * `include/engine/ui/rect.h` — Added verb-prefixed `ComputeAnchoredRect` with `AnchorRect` forwarding to it.
  * `docs/adr/0015-header-naming-and-ecs-wrapper-boundaries.md`, `docs/adr/README.md` — Recorded ADR 0015.
  * `tests/tilemap_ecs_test.cpp`, `tests/CMakeLists.txt` — Added 3 unit test cases (`TilemapStandaloneTest`, `TilemapEcsWrapperTest`, `HeaderNamingAliasesTest`).
* **Verification Outputs**:
  * `make format`: `PASS` (`Formatting complete.`)
  * `make build`: `PASS` (zero errors; zero new warnings)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 108`)
  * `clang-format --dry-run --Werror`: `PASS` across `include/`, `src/`, `tests/`, `demos/`, `tools/`

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: Temporary compatibility aliases (`engine::renderer::TilemapComponent` and `engine::ui::AnchorRect`) remain for downstream non-breaking migration and can be removed in a future major release.
* **Audit Summary**: Verified zero GLFW/OpenGL/GLAD/ImGui/Lua/`miniaudio`/`src/` header leakage and zero `using namespace` in `include/engine/`, zero compiler warnings, strict RAII and hot-loop discipline, ADR 0015 indexed, and `108/108` unit tests passing.
