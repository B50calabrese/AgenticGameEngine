# Engine Documentation Wiki

Welcome to the **Agentic Game Engine Wiki**. This wiki serves as the single source of truth for the engine's architecture, subsystem designs, public API contracts, feature specs, and decision records.

> **Post-Approval Mandate**: Any significant change (new subsystem, public API evolution, build configuration change, or architectural decision) **must synchronize this wiki** via `.agents/skills/engine-documentation/SKILL.md` once its spec reaches `status: APPROVED`.

---

## 📚 Wiki Directory & Navigation

```text
docs/
├── README.md                      # [You Are Here] Wiki Home & Master Portal
├── specs/                         # 4-Agent Feature Spec State Machine
│   ├── README.md                  # State transitions, ownership & cold-start rules
│   └── TEMPLATE.md                # Canonical feature spec template
├── architecture/                  # High-level architecture & system design
│   └── overview.md                # System topology, layers, and data flow
├── tutorials/                 # 1:1 paired walkthroughs with demos/tutorials/ (01..08)
│   ├── README.md              # Tutorial learning-path index
│   ├── 01_hello_app.md        # Application, AssetManager, Input Actions & RenderQueue
│   ├── 02_ecs_physics_camera.md # ECS Registry, Physics2D Triggers & Camera2D
│   ├── 03_lua_hierarchy_events.md # Hierarchy trees, Lua _ENV & EntityEvents
│   ├── 04_tilemap_and_lighting.md # TilemapComponent, Greedy Colliders & LightRenderer2D
│   ├── 05_virtual_res_and_ui.md # Virtual Resolution, GetVirtualMousePosition & UIContext
│   ├── 06_composite_sprites_audio.md # ECS-Agnostic CompositeSprite & Spatial Audio
│   ├── 07_astar_and_serialization.md # AStarGrid2D, SaveState & SceneSerializer
│   └── 08_debug_draw_and_console.md # DebugDraw2D, DevConsole & StatsOverlay
├── subsystems/                    # Living documentation for each subsystem
│   ├── core.md                    # Application (fixed timestep), AssetManager, EventBus, SceneManager, Tween, Clock, Log
│   ├── input.md                   # Keyboard/mouse/gamepad polling, GetMousePositionBottomLeft & actions
│   ├── math.md                    # Linear algebra, Vector2/3/4, Matrix4, Transform, math_utils
│   ├── platform.md                # Abstract Window interface & GLFW backend lifecycle
│   ├── renderer.md                # HAL, BlendMode, Framebuffer, PrimitiveRenderer, Camera2D, Material2D, LightRenderer2D, PostProcessor, Particles, Tilemap, Tileset/TilesetLoader, Font
│   ├── ui.md                      # Immediate-mode 2D UI, ComputeAnchoredRect, 9-Slice, Widgets & Focus Nav
│   ├── ecs.md                     # SparseSet ECS, Generational EntityId, Hierarchy, EntityEvents, TilemapComponent & AnimationSystem
│   ├── audio_serialization.md     # miniaudio AudioEngine (SFX pool), SceneSerializer (incl. Camera2D), SaveState & ProjectManifest
│   ├── debug.md                   # DevConsole & StatsOverlay
│   ├── physics.md                 # 2D Physics, layer/mask contacts, Raycast2D, OverlapCircle & OverlapBox
│   └── scripting.md               # Lua 5.4 integration, isolated _ENV, on_update(dt) & Hot-Reload
├── guides/                        # Practical guides for consumers & developers
│   ├── api_decision_matrix.md     # "Which system do I use?" quick-reference matrix
│   ├── frame_loop_and_render_passes.md # Canonical frame loop & render pass ordering
│   ├── end_to_end_systems_guide.md# Production multi-system architecture & CLI workflow
│   ├── submodule_guide.md         # Embedding the engine via git submodule & Application quick-start
│   ├── coordinates_and_patterns.md# Coordinate spaces, OpenGL UVs, and Standalone vs. ECS patterns
│   ├── composite_sprites_and_packing.md # ECS-agnostic CompositeSprite API & sprite_pack.py workflow
│   ├── visuals_audio_physics_guide.md # Material2D, Particles, Spatial Physics, Audio & Gamepad Input
│   ├── ui_debug_and_tools_guide.md# UIContext HUDs, DevConsole/StatsOverlay, ProjectManifest & Tools
│   └── lua_scripting_reference.md # Complete Lua engine.* API, events & script lifecycle reference
├── standards/                     # Pointers to canonical skills & REVIEW.md
│   ├── cpp_guidelines.md          # Pointer to google-cpp-style & code-optimization skills
│   └── wiki_maintenance.md        # Pointer to engine-documentation skill
├── archive/                       # Historical project records
│   └── tasks_archive.md           # Completed Milestones 0-11 & session handoff archive
├── migrations/                    # Versioned downstream submodule upgrade checklists
│   └── v0.2.md                    # v0.1.x -> v0.2.0 migration guide
└── adr/                           # Architecture Decision Records
    ├── README.md                  # ADR Index
    ├── 0001-record-architecture-decisions.md
    ├── 0002-submodule-friendly-cmake-and-makefile.md
    ├── 0003-abstract-window-interface-and-glfw-backend.md
    ├── 0004-rendering-primitives-and-hardware-abstraction.md
    ├── 0005-linear-algebra-and-transform-primitives.md
    ├── 0006-polling-input-and-frame-timestep.md
    ├── 0007-ecs-hierarchy-and-entity-events.md
    ├── 0008-sparse-set-ecs-architecture.md
    ├── 0009-lua-scripting-and-ecs-bindings.md
    ├── 0010-2d-physics-and-collision-model.md
    ├── 0011-scene-project-and-save-serialization.md
    ├── 0012-immediate-mode-ui-and-debug-overlay.md
    ├── 0013-materials-particles-tilemaps-and-miniaudio.md
    ├── 0014-responsive-ui-physics-queries-and-camera2d.md
    ├── 0015-header-naming-and-ecs-wrapper-boundaries.md
    ├── 0016-tileset-utilities-and-lua-data-loader.md
    ├── 0017-ecs-agnostic-composite-sprites-and-packing-pipeline.md
    ├── 0018-texture-atlas-layered-queue-and-world-space-materials.md
    └── 0019-repo-wide-package-layering-versioning-and-governance.md
```

---

## 🗺️ Quick Links by Role

### 🎮 Downstream Game Creators (Submodule Consumers)
* [API Decision Matrix](guides/api_decision_matrix.md) & [Canonical Frame Loop & Render Passes](guides/frame_loop_and_render_passes.md): Start here to pick the right subsystem and wire passes in order.
* [Guided Tutorials](tutorials/README.md): Progressive hands-on walkthroughs paired with `demos/tutorials/` plus the [End-to-End Systems Guide](guides/end_to_end_systems_guide.md).
* [Submodule Consumer Guide](guides/submodule_guide.md): How to embed the engine via `git submodule`, CMake, and `engine::app::Application`.
* [Coordinates & Usage Patterns](guides/coordinates_and_patterns.md): Bottom-left vs. top-left coordinate spaces, `stbi_set_flip_vertically_on_load(1)` UV math, `Camera2D` transforms, and Standalone vs. ECS APIs.
* [Composite Sprites & Packing Toolchain](guides/composite_sprites_and_packing.md): Standalone `CompositeSprite` / `RigRegistry` / `VisualCatalog` runtime API and `tools/sprite_pipeline/sprite_pack.py` (`init-rig`, `preview`, `equip`, `build`).
* [Visuals, Audio, Input & Spatial Physics](guides/visuals_audio_physics_guide.md): `Material2D` presets/hot-reload, `ParticleSystem`, `Raycast2D`/`OverlapCircle`/`OverlapBox`, `AudioEngine`, and gamepad actions.
* [UI, Debug Overlays & Authoring Tools](guides/ui_debug_and_tools_guide.md): `UIContext` widgets & focus navigation, `DevConsole`, `StatsOverlay`, `ProjectManifest`, Editor, `age_runtime`, and `age_cli`.
* [Lua Scripting Reference](guides/lua_scripting_reference.md): Script lifecycle (`on_create()`, `on_update(dt)`), built-in events, and full `engine.*` API table.
* [Developer CLI Tooling (`age_cli`)](../tools/age_cli/README.md): Offline sprite atlas conversion, tilemap collider inspection, Lua scaffolding, and `.age`/`.scene` validation.
* [Architecture Overview](architecture/overview.md): High-level layers and subsystem boundaries.
* [Core Subsystem](subsystems/core.md): `Application`, `AssetManager`, `SceneManager`, `EventBus`, logging, and versioning.

### 🛠️ Engine Contributors & Agents
* [Feature Spec State Machine](specs/README.md): How work flows across `orchestrator`, `systems`, `coding`, and `reviewer`.
* [Wiki Maintenance Protocol](standards/wiki_maintenance.md): Post-approval wiki sync rules.
* [C++ Guidelines & Style](standards/cpp_guidelines.md): Google C++17 & RAII standards.
* [Architecture Decision Records (ADRs)](adr/README.md): Rationale behind foundational technical choices.

### 🧩 Subsystem Reference
* [Core](subsystems/core.md) | [Platform](subsystems/platform.md) | [Math](subsystems/math.md) | [Input](subsystems/input.md)
* [Renderer](subsystems/renderer.md) | [UI](subsystems/ui.md) | [Debug](subsystems/debug.md)
* [ECS](subsystems/ecs.md) | [Physics (2D)](subsystems/physics.md) | [Scripting (Lua)](subsystems/scripting.md) | [Audio & Serialization](subsystems/audio_serialization.md)
