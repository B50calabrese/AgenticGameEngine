# `tools/sheet_packer`

Optional Pillow-based sprite-sheet and tileset packer for `AgenticGameEngine` (kept separate from the stdlib-only `tools/age_cli/`).

## Installation

```bash
pip install -r tools/sheet_packer/requirements.txt
```

## Usage

### Single-Sheet Mode

```bash
python3 tools/sheet_packer/pack_sheet.py \
  --input raw_hero.png \
  --cols 6 --rows 7 \
  --cell-w 48 --cell-h 48 \
  --anchor bottom \
  --floodfill-bg --bg-threshold 242 \
  --out-png packed/hero_sheet.png \
  --out-json packed/hero_sheet.json
```

### Batch Config Mode

```bash
python3 tools/sheet_packer/pack_sheet.py --config demos/games/emberkeep/assets/emberkeep_pack.json
```

Generated `.json` manifests emit bottom-left OpenGL UVs (`origin: "bottom-left"`) and frame durations/events compatible with `python3 tools/age_cli/age_tool.py atlas-convert`.

## Tests

```bash
python3 -m unittest discover -s tools/sheet_packer/tests -v
```
