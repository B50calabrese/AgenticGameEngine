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

* **Core & Lifecycle**: `engine::app::Application` RAII runner (`AppConfig`, `--frames N`, `FixedTimestepAccumulator` / `OnFixedUpdate`), `engine::assets::AssetManager` (`SetAssetRoot`, `ResolvePath`, ref-counted `Texture2D`/`Font` cache with `TextureSpecification` options), `SceneManager` (`EnableSceneManager`, `AttachSceneManager`) + `Tween`/`easing`, `EventBus::Global()`, `Clock`/`Timestep`, and leveled `Log`.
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

# Run architecture DAG, header hygiene & strict documentation checks
make check
make docs-check
make docs

# Launch Tutorial 01 (tut_01_hello_app) — tutorials 01..08 via make tut-01..tut-08
make demo

# Run clang-format across include/, src/, tests/, demos/, and tools/
make format

# Clean build artifacts
make clean
```

See [demos/README.md](demos/README.md) for the three-tier demo catalog (7 Tech Demos, 8 Guided Tutorials `make tut-01..08`, and 3 End-to-End Game Demos, all supporting `--frames N` for headless smoke testing), [docs/tutorials/](docs/tutorials/README.md) for step-by-step tutorial walkthroughs, [CHANGELOG.md](CHANGELOG.md) for release notes, and [docs/migrations/v0.2.md](docs/migrations/v0.2.md) for upgrading from `0.1.x`.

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
Subclass `engine::app::Application` for automatic window setup, OpenGL initialization, frame timing, and clean shutdown:

```cpp
#include <engine/engine.h>

class MyGameApp : public engine::app::Application {
 public:
  explicit MyGameApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot("assets");
    ENGINE_LOG_INFO("MyGame started (Engine " + engine::GetVersionString() + ")");
  }

  void OnUpdate(float dt) override {
    x_ += 120.0f * dt;
    if (x_ > 960.0f) {
      x_ = -80.0f;
    }
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        x_, 230.0f, 80.0f, 80.0f, engine::renderer::draw2d::Color::Cyan());
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

 private:
  float x_ = 100.0f;
};

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "MyGame";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  MyGameApp app(std::move(config));
  return app.Run();
}
```

For full integration details, see the **[Submodule Consumer Guide](docs/guides/submodule_guide.md)** or explore the **[Documentation Wiki](docs/README.md)**.

---

## Project Structure

```text
.
├── include/engine/        # Public API headers (4-layer acyclic DAG; module umbrellas + engine.h)
│   ├── engine.h           # Top-level umbrella including all 14 module umbrellas
│   ├── core/              # Layer 0: Clock, Timestep, Timer, Easing, EventBus, Log, Scene, Version
│   ├── math/              # Layer 0: Vector2/3/4, Matrix4, Transform, AStarGrid2D, Random, SpatialHash
│   ├── platform/          # Layer 0: Abstract Window interface
│   ├── assets/            # Layer 1: AssetManager (ref-counted Texture2D/Font cache)
│   ├── audio/             # Layer 1: AudioEngine (miniaudio mixer + spatial panning)
│   ├── input/             # Layer 1: Input polling, virtual mouse remap, actions, gamepads
│   ├── renderer/          # Layer 1: hal/, draw2d/, effects/, sprites/, tilemap/ (+ 0.2.x shims)
│   ├── serialization/     # Layer 1: SaveState, ProjectManifest
│   ├── ui/                # Layer 1: UIContext, Rect, Anchor, ComputeAnchoredRect, NineSliceBorder
│   ├── debug/             # Layer 2: DebugDraw2D, DevConsole, StatsOverlay
│   ├── ecs/               # Layer 2: Registry (ConstView), Hierarchy, EntityEvents, split components,
│   │                      #          Camera2DSystem, Lighting2DSystem, ParticleSystem, SceneSerializer
│   ├── physics/           # Layer 2: StepPhysics2D (lifetime-safe cache), Raycast2D, Overlap*
│   ├── scripting/         # Layer 2: LuaState, ScriptSystem
│   └── app/               # Layer 3: Application, AppConfig, ScaleMode, ViewportRect
├── src/engine/            # Internal engine implementation (private)
├── tests/                 # Unit test suite using Google Test
├── demos/                 # Three-tier demos and shared assets
│   ├── README.md          # Three-tier demo catalog & Makefile targets
│   ├── assets/            # Shared demo sprite sheets & world textures
│   ├── common/demo_assets.h
│   ├── editor_samples/    # Sample .scene and .lua files for age_runtime testing
│   ├── tech/              # 7 focused feature sandboxes
│   ├── tutorials/         # 8 progressive 1:1 paired tutorials (make tut-01..tut-08)
│   └── games/             # 3 modular C++ games (action_adventure, platformer, emberkeep)
├── tools/                 # Standalone CLI & runtime tools (ENGINE_BUILD_TOOLS)
│   ├── CMakeLists.txt
│   ├── age_cli/           # Stdlib-only Python CLI (atlas-convert, tilemap-inspect, scaffold-lua, validate)
│   ├── sprite_pipeline/   # Python 3 + Pillow composite sprite rig/packing CLI
│   └── runtime/           # Standalone .age project / .scene runtime (age_runtime)
├── docs/                  # Living Engine Documentation Wiki (docs/README.md)
│   ├── specs/             # Feature spec state machine (README.md, TEMPLATE.md)
│   ├── migrations/        # Versioned downstream submodule upgrade checklists (v0.2.md)
│   ├── architecture/      # High-level 4-layer DAG architecture overview
│   ├── tutorials/         # 8 step-by-step guides paired 1:1 with demos/tutorials/
│   ├── subsystems/        # Deep dives into each engine subsystem
│   ├── guides/            # API Decision Matrix, Frame Loop & Render Passes, Submodule, Lua, Tools
│   ├── standards/         # Pointers to canonical skills & REVIEW.md
│   ├── archive/           # Archived milestones and session logs
│   └── adr/               # Architecture Decision Records (0001–0019)
├── scripts/
│   ├── check_architecture.py # 4-layer DAG, vendor isolation, const_cast & cache check (`make check`)
│   ├── check_docs.py      # Strict doc links, stale tokens, 100% header coverage & CHANGELOG gate
│   └── check_spec_gate.sh # Validates spec APPROVED state & allowed_paths scope
├── CHANGELOG.md           # Keep a Changelog + SemVer + Breaking Migration Old -> New mappings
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
