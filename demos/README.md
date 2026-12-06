# AgenticGameEngine Demos

All demos live under `demos/` and support `--frames N` for automated headless smoke testing (e.g. `./build/demos/m13_demo --frames 10`).

---

## 1. Tutorials (Subsystem & Milestone Showcases)
| Target | `Makefile` / Command | What It Teaches |
| :--- | :--- | :--- |
| `sandbox_demo` | `make demo` | Minimal engine smoke app |
| `window_demo` | `make window-demo` | Windowing & OpenGL context (`PLAT-01`) |
| `primitives_demo` | `make primitives-demo` | Batched 2D quads, lines, circles & math (`REND-01`) |
| `textures_demo` | `make textures-demo` | `Texture2D` & `RenderQueue` Z-sorting (`REND-02`, `REND-03`) |
| `font_demo` | `make font-demo` | TrueType `Font` atlas rendering (`REND-04`) |
| `ui_demo` | `make ui-demo` | Immediate-mode `UIContext` (`UI-01`) |
| `lua_demo` | `make lua-demo` | Embedded Lua 5.4 bindings (`LUA-01`) |
| `scene_demo` | `make scene-demo` | `SceneManager` & `Easing` tweens (`CORE-02`) |
| `ecs_demo` | `make ecs-demo` | `Registry`, `SparseSet`, `View<...>` (`ECS-01..03`) |
| `audio_demo` | `make audio-demo` | SFX & music playback (`AUD-01`) |
| `save_demo` | `make save-demo` | `SaveState` & `ProjectManifest` (`SER-01`) |
| `ecs_lua_demo` | `make ecs-lua-demo` | ECS `ScriptComponent` & hot-reload (`LUA-02`) |
| `debug_demo` | `make debug-demo` | `DevConsole` & `StatsOverlay` (`DBG-01`, `DBG-02`) |
| `sprite_anim_demo` | `make sprite-anim-demo` | Sprite-sheet frame animation |
| `hierarchy_demo` | `make hierarchy-demo` | ECS Object Trees & `EntityEvents` (`ECS-04`) |
| `m11_demo` | `make m11-demo` | Lua `_ENV` isolation, `EventBus`, Input Actions, `Framebuffer`, `AssetManager` |
| `m12_demo` | `make m12-demo` | `Material2D`, `ParticleSystem`, `TilemapSystem`, `AnimationSystem`, `miniaudio` |
| `m13_demo` | `make m13-demo` | Anchored UI/9-Slice/Widgets, Physics layers/`Raycast2D`, `Camera2D`, `Application` |

## 2. Games (Playable Prototypes & Showcase Games)
| Target | `Makefile` / Command | Description |
| :--- | :--- | :--- |
| `breakout_demo` | `make breakout` | Interactive Breakout arcade prototype (`GAME-01`) |
| `platformer_demo` | `make platformer` | Interactive 2D Platformer prototype (`GAME-02`) |
| `action_adventure` | `make action-adventure` | 5-Room Top-Down Action Adventure (`GAME-03`) |

## 3. Tools (Editor & Standalone Runtime)
| Target | `Makefile` / Command | Description |
| :--- | :--- | :--- |
| `editor` | `make editor` | Dear ImGui 2D Game Editor (`EDIT-01..06`) |
| `age_runtime` | `./build/demos/age_runtime` | Standalone `.age` project / `.scene` runtime |
