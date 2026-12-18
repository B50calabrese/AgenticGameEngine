---
feature: composite-sprites-and-pipeline
status: APPROVED
owner: orchestrator
allowed_paths:
  - CMakeLists.txt
  - Makefile
  - AGENTS.md
  - cmake/AgenticSpritePipeline.cmake
  - include/engine/engine.h
  - include/engine/renderer/
  - include/engine/ecs/composite_sprite_component.h
  - include/engine/ecs/render_components.h
  - src/engine/renderer/
  - tests/CMakeLists.txt
  - tests/composite_sprite_test.cpp
  - tools/sprite_pipeline/
  - demos/CMakeLists.txt
  - demos/README.md
  - demos/tech/composite_sprites/
  - docs/README.md
  - docs/adr/
  - docs/guides/composite_sprites_and_packing.md
  - docs/guides/ui_debug_and_tools_guide.md
  - docs/subsystems/renderer.md
  - scripts/check_docs.py
---

# Feature Spec: `composite-sprites-and-pipeline`

## Goal & Acceptance Criteria

* **Summary**:
  * Add an **ECS-agnostic C++17 composite sprite module** (layered rig slots, data-driven direction draw orders, socket anchors/rotations/`z_bias`, `palette_id` pass-through, atomic 64-bit depth sorting, and standalone draw-list building) paired with a **developer-first Python 3 + Pillow sprite-packing CLI** (`tools/sprite_pipeline/sprite_pack.py`) supporting presets, visual dry-run previews, messy sprite-sheet normalization, socket extraction, atlas packing, one-command equipping, and declarative `sprite_pack.json` rebuilds.
* **Functional Requirements**:
  * [x] Standalone C++17 value types (`CompositeSprite`, `LayerSlot`, `SocketRig`, `RigRegistry`, `VisualCatalog`) and stateless functions (`AdvanceCompositeAnimation`, `BuildCompositeDrawList`, `SubmitCompositeSprite`, `EquipVisual`, `UnequipLayer`, `SetAnimation`, `QuerySocketTransform`) work cleanly with **zero dependency on ECS**.
  * [x] Optional thin ECS adapter header (`include/engine/ecs/composite_sprite_component.h`) forwards ECS registry views to the standalone core API with zero reverse dependency from `include/engine/renderer/` or `src/engine/renderer/` to `engine/ecs/`.
  * [x] Zero genre coupling (no hardcoded anatomy or facing enums) inside `include/` or `src/`. Directions, layers, socket marker RGB keys, and per-direction draw orders are 100% data-driven via JSON.
  * [x] Private C++17 JSON parser (`src/engine/renderer/mini_json.{h,cpp}`) validates `*.sockets.json`, `*.atlas.json`, and `visual_catalog.json` loudly at load time, converting JSON top-left coordinates to OpenGL Y-up offsets once on load.
  * [x] `tools/sprite_pipeline/sprite_pack.py` implements `init-rig`, `preview`, `normalize`, `pack`, `equip`, and `build` subcommands cleanly with Python unit tests and a `make sprite-pipeline-test` target.
  * [x] Optional CMake helper (`cmake/AgenticSpritePipeline.cmake`), developer guide (`docs/guides/composite_sprites_and_packing.md`), and updated `AGENTS.md` / wiki docs match exact CLI flags and C++ APIs.
* **Non-Functional Constraints & Edge Cases**:
  * **Zero per-frame heap allocations** in `BuildCompositeDrawList` and `AdvanceCompositeAnimation` when caller-owned output vectors hold pre-allocated capacity.
  * **Zero public header leaks**: `include/engine/renderer/` composite headers must never `#include` GLFW, OpenGL/GLAD, Lua, ImGui, `engine/ecs/*`, or JSON parser headers.
  * **`tools/age_cli/` isolation**: Keep `tools/age_cli/` 100% Python stdlib-only.
* **Acceptance Criteria**:
  * [x] `make build`, `make test`, `make sprite-pipeline-test`, `make age-tool-test`, `make docs-check`, and `make format` all pass with zero warnings/errors.
  * [x] End-to-end integration test generates assets via `sprite_pack.py` (`init-rig`, `preview`, `equip`, `build`) and verifies C++ runtime `EquipVisual` + `AdvanceCompositeAnimation` + `BuildCompositeDrawList` UVs, transforms, and sort order.

---

## Architecture & Public API Contract

### 1. Namespaces, Paths & Core Constraints
* **Core Namespace & Files (Zero ECS references or includes):**
  * `include/engine/renderer/composite_sprite.h` (`namespace engine::renderer`)
  * `include/engine/renderer/socket_rig.h` (`namespace engine::renderer`)
  * `include/engine/renderer/visual_catalog.h` (`namespace engine::renderer`)
  * `include/engine/renderer/composite_sprite_renderer.h` (`namespace engine::renderer`)
  * Private sources: `src/engine/renderer/mini_json.{h,cpp}`, `src/engine/renderer/socket_rig.cpp`, `src/engine/renderer/visual_catalog.cpp`, `src/engine/renderer/composite_sprite_renderer.cpp`.
* **Optional ECS Adapter (Strictly Isolated):**
  * `include/engine/ecs/composite_sprite_component.h` (`namespace engine::ecs`) forwarding to standalone `engine::renderer::*` functions.
* **Coordinate & Depth Conventions:**
  * JSON pixel coordinates (`foot_pivot_px`, socket `pos`, atlas `px`) use image top-left origin `(0, 0)` with `+Y` downward.
  * `RigRegistry::LoadSocketsJson` converts socket `pos = [sx, sy]` once on load into OpenGL Y-up offsets relative to `foot_pivot_px = [fx, fy]`:
    * `offset_px = {sx - fx, fy - sy}`
    * `foot_pivot_norm_gl = {fx / frame_w, 1.0f - (fy / frame_h)}`
  * `z_bias` is clamped to `[-16, +16]`.
  * `sub_layer = clamp(64 + static_cast<int>(order_slot) * 2 + static_cast<int>(z_bias) * 3, 0, 255)`.
  * 64-bit sort key: `(quantized_world_depth << 8) | static_cast<std::uint64_t>(sub_layer)`, where `quantized_world_depth = static_cast<std::uint64_t>(llround(clamp(world_depth, -1.6e7f, 1.6e7f) * 65536.0) + (1LL << 40))`. Lower `sort_key` draws first (back-to-front).
  * `mirror_x == true` negates `offset_px.x`, mirrors `pivot.x = 1.0f - pivot.x`, negates quad `rotation_radians`, toggles `flip_x`, and maps gameplay socket angle to `180.0f - rot_deg`.
  * `palette_id == 0` signifies identity pass-through (no palette remap).

### 2. Core C++17 Signatures

```cpp
namespace engine::renderer {

inline constexpr std::size_t kMaxCompositeLayers = 16;
inline constexpr std::uint16_t kInvalidRigId = 0;
inline constexpr std::uint32_t kInvalidVisualId = 0;
inline constexpr std::uint32_t kInvalidAtlasRegionId = 0;
inline constexpr std::uint16_t kInvalidSocketId = 0xFFFFu;
inline constexpr std::uint8_t kInvalidLayerIndex = 0xFFu;
inline constexpr std::int8_t kMinZBias = -16;
inline constexpr std::int8_t kMaxZBias = 16;

enum class SlotBindingMode : std::uint8_t {
  kEmpty = 0,
  kSyncedSheet = 1,
  kSocketSprite = 2,
};

struct LayerSlot {
  SlotBindingMode mode = SlotBindingMode::kEmpty;
  std::uint32_t visual_id = kInvalidVisualId;
  std::uint32_t texture_id = 0;
  std::uint32_t region_id = kInvalidAtlasRegionId;
  std::uint16_t socket_id = kInvalidSocketId;
  std::uint16_t palette_id = 0;
  std::int8_t z_bias = 0;
  Color tint = Color::White();
  bool visible = true;
};

struct CompositeSprite {
  std::array<LayerSlot, kMaxCompositeLayers> layers{};
  std::uint16_t rig_id = kInvalidRigId;
  std::uint16_t clip_id = 0;
  std::uint16_t facing_idx = 0;
  std::uint16_t frame_index = 0;
  float frame_timer = 0.0f;
  float playback_speed = 1.0f;
  bool mirror_x = false;
  bool loop = true;
  bool finished = false;
};

// In socket_rig.h:
struct FrameSocketPose { ... };
struct ClipEventMarker { ... };
struct ClipMeta { ... };
struct SocketRig { ... };
class RigRegistry { ... };

// In visual_catalog.h:
struct AtlasRegion { ... };
struct VisualEntry { ... };
class VisualCatalog { ... };

bool EquipVisual(CompositeSprite* sprite, const RigRegistry& rigs, const VisualCatalog& catalog,
                 std::uint32_t visual_id, std::uint16_t palette_override = 0,
                 std::int8_t z_bias_override = 0);
bool EquipVisualByName(CompositeSprite* sprite, const RigRegistry& rigs,
                       const VisualCatalog& catalog, const std::string& visual_name,
                       std::uint16_t palette_override = 0, std::int8_t z_bias_override = 0);
bool UnequipLayer(CompositeSprite* sprite, std::uint8_t layer_index);
bool UnequipLayerByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& layer_name);
bool SetAnimation(CompositeSprite* sprite, const RigRegistry& rigs, std::uint16_t clip_id,
                  bool restart = true);
bool SetAnimationByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& clip_name, bool restart = true);

// In composite_sprite_renderer.h:
struct CompositeAnimEvent {
  std::uint16_t clip_id = 0;
  std::uint16_t frame_index = 0;
  const char* event_name = nullptr;
};

struct CompositeQuad {
  std::uint64_t sort_key = 0;
  std::uint32_t texture_id = 0;
  std::shared_ptr<Texture2D> texture;
  engine::math::Vector2 position{0.0f, 0.0f};
  engine::math::Vector2 size{0.0f, 0.0f};
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  engine::math::Vector2 pivot{0.5f, 0.5f};
  float rotation_radians = 0.0f;
  Color tint = Color::White();
  std::uint16_t palette_id = 0;
  bool flip_x = false;
  bool flip_y = false;
  std::uint8_t layer_index = 0;
  std::uint8_t sub_layer = 0;
};

struct SocketTransform {
  engine::math::Vector2 position{0.0f, 0.0f};
  float rotation_deg = 0.0f;
  bool visible = false;
};

std::uint64_t PackCompositeSortKey(float depth, std::uint8_t sub_layer);
void AdvanceCompositeAnimation(CompositeSprite* sprite, const RigRegistry& rigs, float dt,
                               std::vector<CompositeAnimEvent>* out_events = nullptr);
std::size_t BuildCompositeDrawList(const CompositeSprite& sprite, const RigRegistry& rigs,
                                   const VisualCatalog& catalog,
                                   const engine::math::Vector2& origin_pos, float depth,
                                   float scale, std::vector<CompositeQuad>* out_quads);
void SubmitCompositeQuads(const std::vector<CompositeQuad>& quads, RenderQueue* queue = nullptr);
void SubmitCompositeSprite(const CompositeSprite& sprite, const RigRegistry& rigs,
                           const VisualCatalog& catalog, const engine::math::Vector2& origin_pos,
                           float depth, float scale,
                           std::vector<CompositeQuad>* scratch_quads,
                           RenderQueue* queue = nullptr);
SocketTransform QuerySocketTransform(const CompositeSprite& sprite, const RigRegistry& rigs,
                                     std::uint16_t socket_id,
                                     const engine::math::Vector2& origin_pos,
                                     float scale = 1.0f);
SocketTransform QuerySocketTransformByName(const CompositeSprite& sprite,
                                           const RigRegistry& rigs,
                                           const std::string& socket_name,
                                           const engine::math::Vector2& origin_pos,
                                           float scale = 1.0f);

}  // namespace engine::renderer
```

### 3. Canonical JSON Schemas

1. **`rig_config.json`**:
   `{ schema_version, rig_id, frame_size_px: [w, h], foot_pivot_px: [fx, fy], sheet_cols, directions: [...], layers: [...], sockets: { "<name>": { anchor_rgb: "#RRGGBB", tip_rgb?: "#RRGGBB" } }, draw_order: { "<dir>": [...] }, clips: { "<clip>": { row_offset?, start_col, frame_count, fps, loop, events?: [...] } }, z_overrides?: { "<clip>": { "<dir>": { "<socket>": <int> } } } }`
2. **`sprite_pack.json`** (declarative developer recipe):
   `{ schema_version, rig_config, assets: [ { visual_id, layer, kind: "synced_sheet"|"socket_sprite", source, mode?, socket?, palette_id?, z_bias?, tint?, remove_bg?, bg_tolerance?, alpha_cutoff?, merge_gap_px?, fit?, grip_px?, extract_grip_marker?, margin?, gutter?, cols?, rows? } ], output: { atlas_dir, atlas_name, pad_px, extrude_edge, flip_uv_y, sockets_out, atlas_out, catalog_out, asset_ids_out? } }`
3. **`*.sockets.json`**:
   `{ schema_version, rig_id, frame_size_px, foot_pivot_px, sheet_cols, sheet_rows, directions, layers, sockets, draw_order, clips: [...], poses: { "<clip>": { "<dir>": { "<frame_idx>": { "<socket>": { pos: [x,y], rot, z_bias, visible } } } } } }`
4. **`*.atlas.json`**:
   `{ schema_version, texture_path, texture_width, texture_height, flip_uv_y, regions: { "<region_id>": { px: [x,y,w,h], uv_min: [u0,v0], uv_max: [u1,v1], pivot: [px,py], is_sheet, cols?, rows?, cell_size_px? } } }`
5. **`visual_catalog.json`**:
   `{ schema_version, texture_path?, visuals: [ { visual_id, rig_id, mode: "synced_sheet"|"socket_sprite", layer, socket?, region_id, palette_id?, z_bias?, tint? } ] }`

### 4. CLI Specification (`tools/sprite_pipeline/sprite_pack.py`)
* `init-rig --preset iso-4way|topdown-4way|rts-8way|sidescroll-2way|custom --cell WxH --cols N --out <dir> [--rig-id <id>]`
* `preview <raw.png> --rig-config <rig.json> [--mode auto|islands|grid|single] [--remove-bg auto|corner|#RRGGBB] [--bg-tolerance N] [--alpha-cutoff N] [--merge-gap-px N] [--cols N] [--rows N] [--margin N] [--gutter N] [--grip-px X,Y] [--extract-grip-marker] --out <preview.png>`
* `normalize <raw.png> --rig-config <rig.json> [--mode auto|islands|grid|single] [--remove-bg none|auto|corner|#RRGGBB] [--bg-tolerance N] [--alpha-cutoff N] [--merge-gap-px N] [--cols N] [--rows N] [--margin N] [--gutter N] [--fit none|downscale-nearest|integer-scale] [--grip-px X,Y] [--extract-grip-marker] [--verify-out <onion.png>] [--out-meta <meta.json>] --out <out.png>`
* `pack --rig-config <rig.json> [--sockets-img <sockets.png>] --inputs <path_or_glob_or_dir...> [--pad-px N] [--extrude-edge] [--flip-uv-y|--no-flip-uv-y] [--atlas-name <name>] [--asset-ids-out <AssetIds.h>] --out-dir <packed_dir>`
* `equip <raw.png> --recipe <sprite_pack.json> --visual-id <id> --layer <layer> --kind synced_sheet|socket_sprite [--socket <socket>] [--palette N] [--z-bias N] [--grip-px X,Y] [--extract-grip-marker] [--mode auto|islands|grid|single] [--remove-bg none|auto|corner|#RRGGBB] [--merge-gap-px N] [--fit ...]`
* `build <sprite_pack.json> [--incremental]`

* **Build / ADR Impact**:
  * CMake / Makefile: register new `src/engine/renderer/*.cpp` files in `CMakeLists.txt`, add `tests/composite_sprite_test.cpp` in `tests/CMakeLists.txt`, add `cmake/AgenticSpritePipeline.cmake`, and add `make sprite-pipeline-test` in `Makefile`.
  * ADR: `docs/adr/0017-ecs-agnostic-composite-sprites-and-packing-pipeline.md`.

---

## Implementation & Verification Log

* **Files Added / Modified**:
  * Public Core Headers: `include/engine/renderer/{composite_sprite.h,socket_rig.h,visual_catalog.h,composite_sprite_renderer.h}`
  * Optional ECS Adapter: `include/engine/ecs/composite_sprite_component.h`, `include/engine/ecs/render_components.h`, `include/engine/engine.h`
  * Private Engine Sources: `src/engine/renderer/{mini_json.{h,cpp},socket_rig.cpp,visual_catalog.cpp,composite_sprite_renderer.cpp}`, `CMakeLists.txt`
  * Python CLI Toolchain: `tools/sprite_pipeline/{sprite_pack.py,README.md,requirements.txt,pipeline/*.py,tests/test_pipeline.py}`
  * CMake / Docs / Tests: `cmake/AgenticSpritePipeline.cmake`, `Makefile`, `AGENTS.md`, `docs/README.md`, `docs/adr/0017-*.md`, `docs/adr/README.md`, `docs/guides/composite_sprites_and_packing.md`, `docs/guides/ui_debug_and_tools_guide.md`, `docs/subsystems/renderer.md`, `scripts/check_docs.py`, `tests/CMakeLists.txt`, `tests/composite_sprite_test.cpp`
* **Verification Outputs**:
  * `make format`: PASS (`clang-format` clean).
  * `make build`: PASS (`-Wall -Wextra -Wpedantic`, zero new warnings).
  * `make test`: PASS (`150/150` tests passed, including all 6 `CompositeSpriteTest` suites + end-to-end CLI-to-C++ integration).
  * `make sprite-pipeline-test`: PASS (`5/5` Python pipeline tests passed).
  * `make age-tool-test`: PASS (`9/9` stdlib CLI tests passed).
  * `make docs-check`: PASS (`68 markdown files checked, 29 headers verified`).

---

## Review Findings

* Audited against `REVIEW.md`: zero ECS coupling (`NO_ECS_TERMS` / `ZERO_ECS_COUPLING`), zero vendor/JSON leakage in `include/engine/`, zero per-frame allocations in `BuildCompositeDrawList` / `AdvanceCompositeAnimation` when buffers are reserved, and clean end-to-end schema round-trip. Approved (`status: APPROVED`).
