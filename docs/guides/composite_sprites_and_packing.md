# Composite Sprites & Sprite Packing Guide

This guide covers the **ECS-agnostic composite sprite runtime** (`include/engine/renderer/composite_sprite*.h`) and the **developer-first packing CLI** (`tools/sprite_pipeline/sprite_pack.py`) for turning raw sprite sheets and static equipment PNGs into data-driven layered characters.

---

## 1. Scaffold a Rig & Socket Swatch Legend (`init-rig`)

Choose a preset (`iso-4way`, `topdown-4way`, `rts-8way`, `sidescroll-2way`, or `custom`):

```bash
python3 tools/sprite_pipeline/sprite_pack.py init-rig \
  --preset iso-4way --cell 48x48 --cols 12 --out assets/hero
```

This creates:
* `rig_config.json` — directions, layer draw orders, clips, and socket RGB marker keys (100% data-driven).
* `sprite_pack.json` — declarative build recipe listing all raw sheets/sprites and output atlas paths.
* `*_sockets_template.png` — blank transparent grid matching `(cols * cell_w) x (directions * cell_h)`.
* `*_sockets_legend.png` — visual swatch card showing exact `#RRGGBB` anchor and tip marker colors to eyedropper in any pixel editor.
* `raw/sheets/`, `raw/sprites/`, and `packed/`.

Paint anchor (`anchor_rgb`) and optional tip (`tip_rgb`) pixels onto a copy of `*_sockets_template.png` to define per-frame weapon/attachment origins and CCW rotations.

---

## 2. Inspect Messy Sheets Before Packing (`preview` -> `normalize`)

Run a non-destructive visual dry-run on messy or uncropped art:

```bash
python3 tools/sprite_pipeline/sprite_pack.py preview raw/messy_body.png \
  --rig-config assets/hero/rig_config.json --remove-bg auto --out preview.png
```

`preview.png` annotates detected bounding boxes, row bands, sequential `row:col` indices, target cell dimensions, and `foot_pivot_px` crosshairs, and prints suggested override flags if detached accessories split (`--merge-gap-px 4`) or frames exceed cell bounds (`--fit downscale-nearest`).

To normalize manually and generate an onion-skin registration check:

```bash
python3 tools/sprite_pipeline/sprite_pack.py normalize raw/messy_body.png \
  --rig-config assets/hero/rig_config.json --mode auto --remove-bg auto \
  --merge-gap-px 2 --verify-out onion_check.png --out assets/hero/raw/sheets/body_clean.png
```

---

## 3. One-Command Equip & Declarative Rebuild (`equip` & `build`)

Equip a raw synced body/armor sheet and an uncropped socket weapon directly into `sprite_pack.json` + `packed/visual_catalog.json`:

```bash
python3 tools/sprite_pipeline/sprite_pack.py equip raw/messy_body.png \
  --recipe assets/hero/sprite_pack.json \
  --visual-id knight_body --layer body --kind synced_sheet \
  --remove-bg auto --merge-gap-px 2 --palette 1

python3 tools/sprite_pipeline/sprite_pack.py equip raw/iron_sword.png \
  --recipe assets/hero/sprite_pack.json \
  --visual-id iron_sword --layer main_hand --kind socket_sprite \
  --socket main_hand --mode single --grip-px 5,20
```

Whenever raw PNGs or sockets change, rebuild deterministically in one command:

```bash
python3 tools/sprite_pipeline/sprite_pack.py build assets/hero/sprite_pack.json --incremental
```

### Optional CMake Build Target (`cmake/AgenticSpritePipeline.cmake`)

In your downstream game's `CMakeLists.txt`:

```cmake
include(cmake/AgenticSpritePipeline.cmake)
age_add_sprite_pack_target(
  TARGET pack_hero_sprites
  RECIPE "${CMAKE_CURRENT_SOURCE_DIR}/assets/hero/sprite_pack.json"
  INCREMENTAL
)
```

---

## 4. Non-ECS C++17 Quickstart

All core composite sprite APIs live in `namespace engine::renderer` as plain value types and stateless functions—no `engine::ecs::Registry` required:

```cpp
#include <engine/engine.h>

engine::renderer::sprites::RigRegistry rigs;
std::uint16_t rig_id = 0;
rigs.LoadSocketsFile("assets/hero/packed/iso_4way_48x48.sockets.json", &rig_id);

engine::renderer::sprites::VisualCatalog catalog;
catalog.LoadAtlasFile("assets/hero/packed/iso_4way_48x48_atlas.atlas.json");
catalog.LoadCatalogFile("assets/hero/packed/visual_catalog.json", nullptr, &rigs);

engine::renderer::sprites::CompositeSprite hero;
hero.rig_id = rig_id;
engine::renderer::sprites::EquipVisualByName(&hero, rigs, catalog, "knight_body", /*palette=*/2);
engine::renderer::sprites::EquipVisualByName(&hero, rigs, catalog, "iron_sword");
engine::renderer::sprites::SetAnimationByName(&hero, rigs, "idle");

std::vector<engine::renderer::sprites::CompositeQuad> quads;
quads.reserve(64);  // Pre-allocate once for zero per-frame heap allocations

// Each frame:
engine::renderer::sprites::AdvanceCompositeAnimation(&hero, rigs, dt);
quads.clear();
engine::renderer::sprites::BuildCompositeDrawList(hero, rigs, catalog, {400.0f, 300.0f}, -300.0f, 1.0f, &quads);
engine::renderer::sprites::SubmitCompositeQuads(quads);
```

### Optional ECS Adapter

If your game already uses `engine::ecs::Registry`, attach `engine::ecs::CompositeSpriteComponent` (`include/engine/ecs/composite_sprite_component.h`) and call `CompositeSpriteSystem::Update(registry, rigs, dt)` and `CompositeSpriteSystem::BuildDrawList(registry, rigs, catalog, &quads)`.

### Runnable Reference Demo

Run `make tech-composite-sprites` (`./build/demos/tech_composite_sprites`, source in [`demos/tech/composite_sprites/main.cpp`](../../demos/tech/composite_sprites/main.cpp)) to see a complete non-ECS interactive demo with procedural art packed via [`generate_demo_assets.py`](../../demos/tech/composite_sprites/generate_demo_assets.py) and `sprite_pack.py`, live equipment toggling, socket debug overlays, and atomic 64-bit depth sorting.
