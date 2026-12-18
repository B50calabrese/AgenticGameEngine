# `sprite_pipeline` — Composite Sprite & Packing Toolchain

Developer-first Python 3 + Pillow CLI (`tools/sprite_pipeline/sprite_pack.py`) for scaffolding data-driven sprite rigs, diagnosing/normalizing messy raw sprite sheets, extracting socket marker transforms, packing power-of-two RGBA8 atlases, and maintaining reproducible `sprite_pack.json` build recipes.

## Quick 4-Command Workflow

```bash
# 1. Scaffold a rig, starter recipe, blank socket template & swatch legend
python3 tools/sprite_pipeline/sprite_pack.py init-rig \
  --preset iso-4way --cell 48x48 --cols 8 --out assets/hero

# 2. Preview slicing & background detection before mutating anything
python3 tools/sprite_pipeline/sprite_pack.py preview raw_body.png \
  --rig-config assets/hero/rig_config.json --remove-bg auto --out preview.png

# 3. One-command equip & pack (synced body sheet + uncropped weapon sprite)
python3 tools/sprite_pipeline/sprite_pack.py equip raw_body.png \
  --recipe assets/hero/sprite_pack.json --visual-id hero_body \
  --layer body --kind synced_sheet --remove-bg auto

python3 tools/sprite_pipeline/sprite_pack.py equip sword.png \
  --recipe assets/hero/sprite_pack.json --visual-id iron_sword \
  --layer main_hand --kind socket_sprite --socket main_hand --mode single --grip-px 5,20

# 4. Deterministic rebuild after editing raw art or sockets
python3 tools/sprite_pipeline/sprite_pack.py build assets/hero/sprite_pack.json --incremental
```

## Running Tests

```bash
make sprite-pipeline-test
```
