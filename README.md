# Agentic Game Engine

A lightweight, modern C++17 and OpenGL game engine architected for 2D games with multi-dimensional extensibility (2.5D/3D), first-class Lua 5.4 scripting support, and built from the ground up to be cleanly consumable as a **git submodule**.

---

## Key Architectural Principles

* **Submodule-First Design**: Embedded seamlessly into downstream game repositories. Public headers in `include/` are strictly decoupled from internal implementation in `src/`, preventing GLFW, OpenGL/GLAD, `miniaudio`, Lua, or Dear ImGui header pollution in consumer projects.
* **Modern CMake & Ergonomic Makefile**: Provides a namespaced CMake target (`engine::engine`) for consumers and a top-level `Makefile` for one-command developer convenience (`make build`, `make test`, `make demo`, `make format`).
* **2D-Focused with Multi-Dimensional Extensibility**: Optimized for 2D sprites, UI, physics, and batch rendering, while structuring math primitives, transform hierarchies, and cameras to generalize to 2.5D or 3D.
* **Strict Google C++17 & RAII Standards**: Enforces the Google C++ Style Guide (`.clang-format`), strict RAII ownership, and deterministic code review rules ([REVIEW.md](REVIEW.md)).
* **4-Agent Spec State Machine & CI Guardrails**: Coordinated across four focused roles (`orchestrator`, `systems`, `coding`, `reviewer`) via feature specs in [`docs/specs/`](docs/specs/README.md), Architecture Decision Records ([`docs/adr/`](docs/adr/README.md)), and automated GitHub Actions CI ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)).

---

## Current Capabilities

* **Core & Lifecycle**: `engine::core::Application` RAII runner (`AppConfig`, `--frames N`, `FixedTimestepAccumulator` / `OnFixedUpdate`), `AssetManager` (`SetAssetRoot`, `ResolvePath`, ref-counted `Texture2D`/`Font` cache with `TextureSpecification` options), `SceneManager` (`EnableSceneManager`, `AttachSceneManager`) + `Tween`/`easing`, `EventBus::Global()`, `Clock`/`Timestep`, and leveled `Log`.
* **Renderer & 2D World**: Batched `PrimitiveRenderer` (`SpriteDrawParams` with `flip_x`/`flip_y`/`pivot`), `RenderCommand::SetBlendMode` (`kAlpha`, `kAdditive`, `kMultiply`, `kNone`), Z-sorted `RenderQueue`, off-screen `Framebuffer` (FBO), `TextureFilter::kNearest`/`kLinear` + `TextureWrap::kClampToEdge`/`kRepeat`, `Camera2DComponent`/`Camera2DSystem` (damped follow, deadzone, world bounds clamping, zoom, trauma screen shake, `ScreenToWorld`/`WorldToScreen`), `Material2D` (6 presets + fragment shader hot-reload), `LightRenderer2D`/`PointLight2DComponent` (additive lightmap + multiplicative composite), ping-pong `PostProcessor` (6 presets), pooled `ParticleSystem`, standalone & multi-layer `Tilemap` + `TileFlagBits` + `Tileset`/`TilesetLoader`, uniform & non-uniform `SpriteFrame` `SpriteAnimation`, and `stb_truetype` `Font`.
* **ECS & Hierarchies**: Generational `EntityId` / `engine::ecs::kNullEntity`, contiguous `SparseSet<T>` pools, `Registry::View<...>` + deferred destruction, intrusive `Hierarchy` parent-child trees + `TransformHierarchySystem`, per-registry `EntityEvents` (`EmitTo`, `EmitUp`, `EmitDown`), `TilemapComponent`/`TilemapSystem` (`SyncColliders`, `SyncAllDirtyColliders`), and `AnimationSystem` (`"anim_frame"`, `"anim_finished"`).
* **Physics (2D)**: `StepPhysics2D` with layer/mask filtering, edge-triggered `"collision_enter"`/`"collision_exit"` and `"trigger_enter"`/`"trigger_exit"` events, `ResetPhysicsContacts`, `Raycast2D`, `OverlapCircle`, and `OverlapBox`.
* **Scripting (Lua 5.4)**: Embedded Lua VM with isolated per-entity `_ENV` sandboxes, `ScriptSystem` hot-reloading, `on_create()` / `on_update(dt)` callbacks, and `engine.*` bindings for rendering, input actions, ECS, hierarchy, `EntityEvents`, audio, and spatial queries.
* **Audio, UI, Serialization & Debug**: `miniaudio` mixer (`AudioEngine` with pre-decoded SFX prototypes + pooled voices + `ma_backend_null` CI fallback), immediate-mode `UIContext` (`ComputeAnchoredRect`, `NineSlicePanel`, `Button`, `ProgressBar`, `Slider`, `Toggle`, `TextInput`, focus navigation), `SceneSerializer` (entities, hierarchy, multi-clip `SpriteComponent`, multi-layer `TilemapComponent`, `Camera2DComponent`) + `SaveState` + `ProjectManifest`, and `DevConsole` + `StatsOverlay`.

---

## Prerequisites

* **Compiler**: C++17 compatible compiler (GCC 9+, Clang 10+, MSVC 2019+)
* **Build System**: CMake 3.16+ and GNU Make
* **System Packages (Linux)**:
  ```bash
  sudo apt update && sudo apt install -y build-essential cmake libglfw3-dev libgl-dev clang-format
  ```
  *(Note: If GLFW is not installed on the system, CMake will automatically download and build it via `FetchContent` when X11 headers are available).*

---

## Quick Start (Standalone Engine Development)

The top-level `Makefile` provides immediate commands for building, testing, and formatting:

```bash
# Build the engine static library, tests, and demos
make build

# Run Google Test unit test suite
make test

# Run Python developer CLI tests (tools/age_cli)
make age-tool-test

# Validate docs links and header accuracy (and generate Doxygen HTML if installed)
make docs-check
make docs

# Launch Tutorial 01 (tut_01_hello_app)
make demo

# Run clang-format across include/, src/, tests/, demos/, and tools/
make format

# Clean build artifacts
make clean
```

See [demos/README.md](demos/README.md) for the three-tier demo catalog (5 Tech Demos, 4 Guided Tutorials, and 2 End-to-End Game Demos, all supporting `--frames N` for headless smoke testing) and [docs/tutorials/](docs/tutorials/README.md) for step-by-step tutorial walkthroughs.

---

## Consuming the Engine as a Git Submodule

Downstream game developers can embed this engine into any Git repository in three simple steps:

### 1. Add Submodule
From your game repository root:
```bash
git submodule add https://github.com/B50calabrese/AgenticGameEngine.git third_party/engine
```

### 2. Configure Your Game's `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.16)
project(MyGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add the engine submodule
add_subdirectory(third_party/engine)

# Link your game to engine::engine
add_executable(MyGame src/main.cpp)
target_link_libraries(MyGame PRIVATE engine::engine)
```

### 3. Write Your Game Entrypoint (`src/main.cpp`)
Subclass `engine::core::Application` for automatic window setup, OpenGL initialization, frame timing, and clean shutdown:

```cpp
#include <engine/engine.h>

class MyGameApp : public engine::core::Application {
 public:
  explicit MyGameApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::core::AssetManager::SetAssetRoot("assets");
    ENGINE_LOG_INFO("MyGame started (Engine " + engine::GetVersionString() + ")");
  }

  void OnUpdate(float dt) override {
    x_ += 120.0f * dt;
    if (x_ > 960.0f) {
      x_ = -80.0f;
    }
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    engine::renderer::PrimitiveRenderer::DrawQuad(
        x_, 230.0f, 80.0f, 80.0f, engine::renderer::Color::Cyan());
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

 private:
  float x_ = 100.0f;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "MyGame";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  MyGameApp app(std::move(config));
  return app.Run();
}
```

For full integration details, see the **[Submodule Consumer Guide](docs/guides/submodule_guide.md)** or explore the **[Documentation Wiki](docs/README.md)**.

---

## Project Structure

```text
.
├── include/engine/        # Public API headers (exposed to submodule consumers)
│   ├── engine.h           # Convenience umbrella header
│   ├── audio/             # AudioEngine (miniaudio wrapper)
│   ├── core/              # Application, AssetManager, Clock, Easing, EventBus, Log, Scene
│   ├── debug/             # DevConsole, StatsOverlay
│   ├── ecs/               # EntityId/kNullEntity, Registry, SparseSet, Hierarchy, EntityEvents, TilemapComponent, AnimationSystem, render_components.h
│   ├── input/             # Input polling, actions, gamepads, KeyCode, MouseButton
│   ├── math/              # Vector2/3/4, Matrix4, Transform, math_utils
│   ├── physics/           # StepPhysics2D, ResetPhysicsContacts, Raycast2D, OverlapCircle, OverlapBox
│   ├── platform/          # Abstract Window interface
│   ├── renderer/          # PrimitiveRenderer, RenderQueue, Framebuffer, Camera2D, Material2D, LightRenderer2D, PostProcessor, Particles, Tilemap, Font
│   ├── scripting/         # LuaState, ScriptSystem
│   ├── serialization/     # SceneSerializer, SaveState, ProjectManifest
│   └── ui/                # UIContext, Rect, Anchor, ComputeAnchoredRect (AnchorRect), NineSliceBorder
├── src/engine/            # Internal engine implementation (private)
├── tests/                 # Unit test suite using Google Test
├── demos/                 # Three-tier demos, shared assets, and editor sample scenes
│   ├── README.md          # Three-tier demo catalog & Makefile targets
│   ├── assets/            # Shared demo sprite sheets (hero_run.png, enemy_run.png)
│   ├── common/demo_assets.h
│   ├── editor_samples/    # Sample .scene and .lua files for editor / runtime testing
│   ├── tech/              # 5 focused feature sandboxes (lighting, visuals_audio, ui_camera_physics, sprites_tilemaps, gameplay_sandbox)
│   ├── tutorials/         # 4 progressive multi-system tutorials (paired with docs/tutorials/)
│   └── games/             # 2 modular C++ games (action_adventure, platformer)
├── tools/                 # Standalone authoring, CLI & runtime tools (ENGINE_BUILD_TOOLS)
│   ├── CMakeLists.txt
│   ├── age_cli/           # Offline Python CLI plugin (atlas-convert, tilemap-inspect, scaffold-lua, validate)
│   ├── editor/            # ImGui 2D editor (EditorApp, menu_bar.*, FBO Scene/Game viewports, Asset Browser, panels)
│   └── runtime/           # Standalone .age project / .scene runtime (age_runtime)
├── docs/                  # Living Engine Documentation Wiki (docs/README.md)
│   ├── specs/             # Feature spec state machine (README.md, TEMPLATE.md)
│   ├── architecture/      # High-level architecture and system design
│   ├── tutorials/         # Step-by-step guides paired with demos/tutorials/ + end-to-end systems guide
│   ├── subsystems/        # Deep dives into each engine subsystem
│   ├── guides/            # Submodule, coordinates/patterns, visuals/audio/physics, UI/tools, and Lua guides
│   ├── standards/         # Pointers to canonical skills & REVIEW.md
│   ├── archive/           # Archived milestones and session logs
│   └── adr/               # Architecture Decision Records (ADRs)
├── scripts/
│   ├── check_docs.py      # Documentation link, staleness & header-symbol validation (`make docs-check`)
│   └── check_spec_gate.sh # Validates spec APPROVED state & allowed_paths scope
├── Doxyfile               # Optional Doxygen API documentation configuration (`make docs`)
├── .agents/
│   ├── agents/            # 4-agent pipeline (orchestrator, systems, coding, reviewer)
│   └── skills/            # On-demand skills (google-cpp-style, code-optimization, etc.)
├── .github/
│   ├── workflows/ci.yml   # Format, CMake build, CTest, and PR spec gate checks
│   └── PULL_REQUEST_TEMPLATE.md
├── AGENTS.md              # Concise root contract, commands, and routing table
├── REVIEW.md              # Deterministic review severities and engine invariants
├── TASKS.md               # Active roadmap and in-flight feature spec tracker
├── CMakeLists.txt         # Submodule-friendly root CMake build file
└── Makefile               # Ergonomic developer commands
```

---

## Multi-Agent Workflow, Spec State Machine & CI

All non-trivial changes move through an artifact-driven handoff contract in `docs/specs/<feature>.md` ([Specification Guide](docs/specs/README.md)):

1. **`orchestrator`** — Dissects work from `TASKS.md`, defines `allowed_paths` and acceptance criteria in `docs/specs/<feature>.md`, and routes to `NEEDS_DESIGN` (or `READY_FOR_CODE` for internal bug fixes). Finalizes wiki updates (`engine-documentation`) and archiving after `APPROVED`.
2. **`systems`** (`NEEDS_DESIGN` -> `READY_FOR_CODE`) — Owns `include/engine/`, `CMakeLists.txt`, `Makefile`, and `docs/adr/`. Locks public API contracts and ADRs.
3. **`coding`** (`READY_FOR_CODE` / `CHANGES_REQUESTED` -> `READY_FOR_REVIEW`) — Implements `src/engine/`, `tests/`, and `demos/` strictly within `allowed_paths`, passing `make build`, `make test`, and `make format`.
4. **`reviewer`** (`READY_FOR_REVIEW` -> `APPROVED` / `CHANGES_REQUESTED`) — Read-only verifier auditing `git diff` against [`REVIEW.md`](REVIEW.md) and `allowed_paths`.

### Automated CI Checks (`.github/workflows/ci.yml`)
On every push to `main` and pull request, GitHub Actions runs on `ubuntu-latest`:
* `clang-format --dry-run --Werror` across `include/`, `src/`, `tests/`, and `demos/`
* CMake `Release` configuration, parallel build, and `ctest --output-on-failure`
* `./scripts/check_spec_gate.sh` on pull requests containing a `docs/specs/<feature>.md` spec (enforcing `status: APPROVED` and `allowed_paths` compliance)

See **[AGENTS.md](AGENTS.md)** and **[docs/adr/README.md](docs/adr/README.md)** for full governance and architectural history.
