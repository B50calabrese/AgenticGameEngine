# AgenticGameEngine Demos

All 22 demo and game targets are defined in [CMakeLists.txt](CMakeLists.txt) and built into `./build/demos/`. Editor and runtime tools are defined in [tools/CMakeLists.txt](../tools/CMakeLists.txt) and built into `./build/tools/`. Most demos support `--frames N` for automated headless smoke testing (e.g. `./build/demos/m13_demo --frames 10`).

---

## 1. Tutorials (Subsystem & Milestone Showcases)

All 17 tutorial demos from `primitives_demo` through `lighting_demo` subclass `engine::core::Application` (handling window creation, renderer/audio lifecycle, frame timing, and `--frames N` parsing automatically). `sandbox_demo` and `window_demo` use minimal standalone entrypoints to smoke-test raw logging and low-level `Window::Create`.

| Target | `Makefile` / Command | Entrypoint | What It Teaches |
| :--- | :--- | :--- | :--- |
| `sandbox_demo` | `make demo` | Standalone `main()` | Minimal engine log & version smoke app |
| `window_demo` | `make window-demo` | Manual `Window::Create` | Raw windowing & OpenGL context (`PLAT-01`) |
| `primitives_demo` | `make primitives-demo` | `engine::core::Application` | Batched 2D quads, lines, circles & math (`REND-01`) |
| `textures_demo` | `make textures-demo` | `engine::core::Application` | `Texture2D` & `RenderQueue` Z-sorting (`REND-02`, `REND-03`) |
| `font_demo` | `make font-demo` | `engine::core::Application` | TrueType `Font` atlas rendering (`REND-04`) |
| `ui_demo` | `make ui-demo` | `engine::core::Application` | Immediate-mode `UIContext` (`UI-01`) |
| `lua_demo` | `make lua-demo` | `engine::core::Application` | Embedded Lua 5.4 bindings (`LUA-01`) |
| `scene_demo` | `make scene-demo` | `engine::core::Application` | `SceneManager` & `Easing` tweens (`CORE-02`) |
| `ecs_demo` | `make ecs-demo` | `engine::core::Application` | `Registry`, `SparseSet`, `View<...>` (`ECS-01..03`) |
| `audio_demo` | `make audio-demo` | `engine::core::Application` (`enable_audio = true`) | SFX & music playback (`AUD-01`) |
| `save_demo` | `make save-demo` | `engine::core::Application` | `SaveState` persistence (`SER-01`) |
| `ecs_lua_demo` | `make ecs-lua-demo` | `engine::core::Application` | ECS `ScriptComponent` & hot-reload (`LUA-02`) |
| `debug_demo` | `make debug-demo` | `engine::core::Application` | `DevConsole` & `StatsOverlay` (`DBG-01`, `DBG-02`) |
| `sprite_anim_demo` | `make sprite-anim-demo` | `engine::core::Application` | Sprite-sheet frame animation |
| `hierarchy_demo` | `make hierarchy-demo` | `engine::core::Application` | ECS Object Trees & `EntityEvents` (`ECS-04`) |
| `m11_demo` | `make m11-demo` | `engine::core::Application` | Lua `_ENV` isolation, `EventBus`, Input Actions, `Framebuffer`, `AssetManager` |
| `m12_demo` | `make m12-demo` | `engine::core::Application` (`enable_audio = true`) | `Material2D`, `ParticleSystem`, `TilemapSystem`, `AnimationSystem`, `miniaudio` |
| `m13_demo` | `make m13-demo` | `engine::core::Application` | Anchored UI/9-Slice/Widgets, Physics layers/`Raycast2D`, `Camera2D`, `Application` |
| `lighting_demo` | `make lighting-demo` | `engine::core::Application` | 2D Lightmap (`LightRenderer2D`) & Ping-Pong `PostProcessor` (`REND-11`) |

## 2. Games (Playable Prototypes & Showcase Games)

The playable game prototypes manage custom multi-system game loops directly.

| Target | `Makefile` / Command | Description |
| :--- | :--- | :--- |
| `breakout_demo` | `make breakout` | Interactive Breakout arcade prototype (`GAME-01`) |
| `platformer_demo` | `make platformer` | Interactive 2D Platformer prototype (`GAME-02`) |
| `action_adventure` | `make action-adventure` | 5-Room Top-Down Action Adventure (`GAME-03`) |

## 3. Tools (Moved to `tools/`)

| Target | `Makefile` / Command | Description |
| :--- | :--- | :--- |
| `editor` | `make editor` (`./build/tools/editor`) | Dear ImGui 2D Game Editor (`tools/editor/`) |
| `age_runtime` | `./build/tools/age_runtime` | Standalone `.age` project / `.scene` runtime (`tools/runtime/`) |
