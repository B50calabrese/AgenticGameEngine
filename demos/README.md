# AgenticGameEngine Demos

Demos are organized into **three tiers** in [CMakeLists.txt](CMakeLists.txt) and built into `./build/demos/` (with the standalone runtime built separately into `./build/tools/` via [tools/CMakeLists.txt](../tools/CMakeLists.txt)). Every C++ demo supports `--frames N` for automated headless smoke testing (e.g. `./build/demos/tut_01_hello_app --frames 5`).

---

## 1. Quick Tech Demos (`demos/tech/`)

Focused, interactive sandboxes demonstrating specific high-impact engine subsystems. All subclass `engine::app::Application`.

| Target | `Makefile` | Source | Features Showcased |
| :--- | :--- | :--- | :--- |
| `tech_lighting` | `make tech-lighting` | `demos/tech/lighting_postprocess/` | `LightRenderer2D`, `PointLight2DComponent`, ping-pong `PostProcessor` (`Bloom`, `Vignette`, `CRT`, `ChromaticAberration`, `ScreenFade`) |
| `tech_visuals_audio` | `make tech-visuals` | `demos/tech/visuals_audio/` | `Material2D` presets, `ParticleSystem`, `TilemapSystem`, multi-clip `AnimationSystem`, `miniaudio` mixer |
| `tech_ui_camera_physics` | `make tech-ui-physics` | `demos/tech/ui_camera_physics/` | `AnchorRect`, `NineSlicePanel`, widgets & focus nav, `Camera2D` deadzone/shake, `Raycast2D` & `OverlapCircle` |
| `tech_sprites_tilemaps` | `make tech-sprites-tilemaps` | `demos/tech/sprites_tilemaps/` | `TextureFilter::kNearest`, `SpriteDrawParams` (`flip_x`/`flip_y`/`pivot`), non-uniform `SpriteFrame` + `"anim_frame"`, multi-layer `TileLayer` + `TileFlagBits`, `SceneSerializer` round-trip |
| `tech_gameplay_sandbox` | `make tech-gameplay` | `demos/tech/gameplay_sandbox/` | `DebugDraw2D`, `SceneManager` overlay stack (`PushScene`/`PopScene`), `time_scale`, `TimerManager`, seeded `Random`, `kOneWay` platforms & `drag`, frustum-culled tilemap, parallax & Y-sort |
| `tech_composite_sprites` | `make tech-composite-sprites` | `demos/tech/composite_sprites/` | ECS-agnostic `CompositeSprite`, `RigRegistry`, `VisualCatalog`, socket markers (`QuerySocketTransformByName`), `z_bias` layering, atomic 64-bit depth sorting, packed via `tools/sprite_pipeline/sprite_pack.py` |
| `tech_world_rendering` | — | `demos/tech/world_rendering/` | `TextureAtlas`, `Hash2D`/`ValueNoise2D`, `SetCullBounds`, `BlendMode::kAdditive`, `Material2D::SetAuxTexture` (`WorldSpaceModulate`, `UVScroll`, `FoliageSway`), layered `(layer, z_index)` `RenderQueue` |
| `tech_fps_25d_sandbox` | `make tech-fps-25d` | `demos/tech/fps_25d_sandbox/` | Opt-in 2.5D extension: `Camera3D`, `StaticMesh3D`, `BillboardRenderer` (`kCylindrical` + `kSpherical`), `Input::SetMouseCaptured`/`GetMouseDelta`, 2D crosshair/viewmodel/HUD overlay |

---

## 2. Guided Tutorial Demos (`demos/tutorials/`)

Progressive multi-system examples showing how to structure real engine applications. Each tutorial has a matching step-by-step walkthrough in **[docs/tutorials/](../docs/tutorials/README.md)**.

| Target | `Makefile` | Wiki Guide | Systems Combined |
| :--- | :--- | :--- | :--- |
| `tut_01_hello_app` | `make tut-01` (`make demo`) | [01: Hello App, Assets & RenderQueue](../docs/tutorials/01_hello_app.md) | `Application`, `AssetManager`, `Input` Actions, `RenderQueue` Z-sorting, `SpriteAnimation`, `Font` |
| `tut_02_ecs_physics_camera` | `make tut-02` | [02: ECS, Physics2D & Camera2D](../docs/tutorials/02_ecs_physics_camera.md) | `Registry`, `StepPhysics2D` layers/masks, trigger `EntityEvents`, `Camera2D` follow/shake, `StatsOverlay` |
| `tut_03_lua_hierarchy_events` | `make tut-03` | [03: Hierarchy, Lua `_ENV` & EntityEvents](../docs/tutorials/03_lua_hierarchy_events.md) | `Hierarchy` trees, `TransformHierarchySystem`, Lua 5.4 `_ENV`, `EmitUp`/`EmitDown`, cascade destroy |
| `tut_04_tilemap_and_lighting` | `make tut-04` | [04: Tilemap, Greedy Colliders & 2D Lighting](../docs/tutorials/04_tilemap_and_lighting.md) | `TilemapComponent`, `TilemapSystem::BakeMergedColliders`, `StepPhysics2D`, `LightRenderer2D` |
| `tut_05_virtual_res_and_ui` | `make tut-05` | [05: Virtual Resolution & `UIContext`](../docs/tutorials/05_virtual_res_and_ui.md) | `ScaleMode::kFitAspect`, `GetVirtualMousePosition()`, `UIContext`, `ComputeAnchoredRect`, widgets & focus nav |
| `tut_06_composite_sprites_audio` | `make tut-06` | [06: `CompositeSprite` & Spatial `AudioEngine`](../docs/tutorials/06_composite_sprites_audio.md) | ECS-agnostic `CompositeSprite`, `RigRegistry`, `VisualCatalog`, `AudioEngine::SetListenerPosition` / `ComputeSpatialAudioParams` |
| `tut_07_astar_and_serialization` | `make tut-07` | [07: `AStarGrid2D` & `SceneSerializer`](../docs/tutorials/07_astar_and_serialization.md) | `BuildAStarGridFromTilemap`, `AStarGrid2D::FindPath`, `SaveState`, `ecs::SceneSerializer` round-trip |
| `tut_08_debug_draw_and_console` | `make tut-08` | [08: `DebugDraw2D` & `DevConsole`](../docs/tutorials/08_debug_draw_and_console.md) | `DebugDraw2D`, `Raycast2D` (const-safe), `DevConsole::RegisterCommand`, `StatsOverlay` |

---

## 3. End-to-End Game Demos (`demos/games/`)

Full playable games showcasing the engine end-to-end from title/gameplay to win/loss states.

| Target | `Makefile` | Location | Description |
| :--- | :--- | :--- | :--- |
| `game_action_adventure` | `make game-adventure` | `demos/games/action_adventure/` | 5-Room Top-Down Action Adventure (modular `ActionAdventureApp` + ECS systems) |
| `game_platformer` | `make game-platformer` | `demos/games/platformer/` | 2D Platformer (modular `PlatformerApp`, moving platforms, AABB physics & coins) |
| `game_emberkeep` | `make game-emberkeep` | `demos/games/emberkeep/` | Emberkeep 3-Room + Boss Lantern-Lit Action Roguelike (`LightRenderer2D`, `PostProcessor`, `TilesetLoader`, `Hierarchy`, `EntityEvents`, Lua 5.4 AI, `UIContext`, `SaveState`, `SceneSerializer`) |

---

## 4. Shared Assets & Authoring Tools

* `demos/assets/`: Shared sprite sheets (`hero_run.png`, `enemy_run.png`), world atlas/surface textures (`world_atlas.png`, `water_tile.jpeg`, `macro_noise.jpeg`, `canopy_shadow.jpeg`, `glow.png`), and `demos/common/demo_assets.h`.
* `demos/editor_samples/`: Sample `.scene` and `.lua` files for testing `age_runtime`.
* `tools/age_cli/` (`python3 tools/age_cli/age_tool.py`, `make age-tool-test`): offline CLI for sprite atlas conversion, tilemap/collider inspection, Lua script scaffolding, and `.age`/`.scene` validation ([tools/age_cli/README.md](../tools/age_cli/README.md)).
* `tools/sprite_pipeline/` (`python3 tools/sprite_pipeline/sprite_pack.py`, `make sprite-pipeline-test`): Python 3 + Pillow CLI for composite rig scaffolding (`init-rig`), messy-sheet normalization (`preview`/`normalize`), socket extraction (`pack`), one-command `equip`, and declarative `sprite_pack.json` builds ([tools/sprite_pipeline/README.md](../tools/sprite_pipeline/README.md)).
* `tools/runtime/` (`./build/tools/age_runtime`) — standalone `.age` / `.scene` runtime.
