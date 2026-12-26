# `age_cli` — Developer CLI Tooling Plugin

Standalone Python 3 standard-library CLI (`tools/age_cli/age_tool.py`) for streamlining content authoring, inspection, Lua scripting, and asset validation in `AgenticGameEngine`. Zero runtime dependencies are added to `src/engine/` or `include/engine/`.

## Subcommands

### 1. `atlas-convert`
Converts a sprite-sheet/atlas JSON manifest **or Aseprite JSON export** (Array or Hash `frames` + `meta.frameTags`) into a `SceneSerializer`-compatible `.scene` snippet (`--format scene`), a C++17 `engine::ecs::SpriteComponent` snippet (`--format cpp`), or normalized bottom-left OpenGL UVs (`--format json`).

```bash
python3 tools/age_cli/age_tool.py atlas-convert atlas.json --format scene --standalone --tag Hero --out hero.scene
python3 tools/age_cli/age_tool.py atlas-convert aseprite_hero.json --format cpp --half-texel-inset
```

### 2. `import-map`
Imports a Tiled (`.tmj`) or LDtk (`.ldtk`) level into a `SceneSerializer`-compatible `.scene` file (flipping Y coordinates to bottom-left world space, translating tile properties/IntGrid layers into `TileFlagBits`, and importing Tiled objects / LDtk entities).

```bash
python3 tools/age_cli/age_tool.py import-map level.tmj --tileset-tex assets/tiles.png --out scenes/level.scene
python3 tools/age_cli/age_tool.py import-map world.ldtk --level Level_0 --out scenes/level0.scene
```

### 2. `tilemap-inspect`
Inspects `TilemapComponent` entities inside a `.scene` file (or standalone JSON tilemap), previews layer ASCII grids (`--ascii`), and computes greedy AABB collision rectangles matching `engine::renderer::BakeTilemapColliders`.

```bash
python3 tools/age_cli/age_tool.py tilemap-inspect level.scene --ascii --export-json colliders.json
```

### 3. `scaffold-lua`
Generates Lua 5.4 entity scripts grounded strictly in `LuaState::RegisterEngineBindings()` (`function on_create()`, `function on_update(dt)`, `engine.on_self`, `engine.emit_up`, `engine.emit_down`, `engine.play_anim`).

```bash
python3 tools/age_cli/age_tool.py scaffold-lua --name Player --preset actor --clips idle,run,attack --events hit --out player.lua
python3 tools/age_cli/age_tool.py scaffold-lua --name Turret --preset hierarchy-node
python3 tools/age_cli/age_tool.py scaffold-lua --name Checkpoint --preset trigger
```

### 4. `validate`
Validates `.age` manifests, `.scene` hierarchy/camera/tilemap/sprite invariants, referenced texture/script/audio files, and static Lua API checks.

```bash
python3 tools/age_cli/age_tool.py validate demos/editor_samples/level1.scene --asset-root .
python3 tools/age_cli/age_tool.py validate game/project.age --asset-root . --strict --json
```

### 5. `check-consumer`
Static anti-footgun linter for downstream consumer C++ sources catching deprecated forwarding headers, `RenderLightmap()` inside `PostProcessor::BeginScene()`, raw `GetMousePosition()` in `UIContext::BeginFrame()`, and `DestroyEntity()` inside `View::Each()`.

```bash
python3 tools/age_cli/age_tool.py check-consumer path/to/game/src
python3 tools/age_cli/age_tool.py check-consumer path/to/game/src --json
```

## Running Tests

```bash
python3 -m unittest discover -s tools/age_cli/tests -v
```
