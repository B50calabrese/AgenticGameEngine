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
├── subsystems/                    # Living documentation for each subsystem
│   ├── core.md                    # Core utilities, logging, EventBus, AssetManager
│   ├── input.md                   # Polling keyboard/mouse/gamepad & action mapping
│   ├── math.md                    # Linear algebra, Vector2/3/4, Matrix4, Transform
│   ├── platform.md                # Window abstraction, events, context lifecycle
│   ├── renderer.md                # HAL, Framebuffer (FBO) & 2D Primitive Batching
│   ├── ui.md                      # Immediate-mode 2D UI, Hit-Testing & Textured Widgets
│   ├── ecs.md                     # Entity Component System (SparseSet, Registry, Components)
│   ├── audio_serialization.md     # AudioEngine, SaveState & ProjectManifest Serialization
│   ├── debug.md                   # DevConsole & StatsOverlay
│   ├── physics.md                 # 2D Physics & AABB Collision Resolution
│   └── scripting.md               # Lua 5.4 Integration, isolated _ENV & Hot-Reload
├── guides/                        # Practical guides for consumers & developers
│   └── submodule_guide.md         # Embedding the engine in downstream games
├── standards/                     # Pointers to canonical skills & REVIEW.md
│   ├── cpp_guidelines.md          # Pointer to google-cpp-style & code-optimization skills
│   └── wiki_maintenance.md        # Pointer to engine-documentation skill
├── archive/                       # Historical project records
│   └── tasks_archive.md           # Completed Milestones 0-11 & session handoff archive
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
    └── 0014-responsive-ui-physics-queries-and-camera2d.md
```

---

## 🗺️ Quick Links by Role

### 🎮 Downstream Game Creators (Submodule Consumers)
* [Submodule Consumer Guide](guides/submodule_guide.md): How to embed the engine via `git submodule` and CMake.
* [Subsystems Overview](architecture/overview.md): What capabilities the engine provides.
* [Core Subsystem](subsystems/core.md): Logging, assertions, assets, and version APIs.

### 🛠️ Engine Contributors & Agents
* [Feature Spec State Machine](specs/README.md): How work flows across `orchestrator`, `systems`, `coding`, and `reviewer`.
* [Wiki Maintenance Protocol](standards/wiki_maintenance.md): Post-approval wiki sync rules.
* [C++ Guidelines & Style](standards/cpp_guidelines.md): Google C++17 & RAII standards.
* [Architecture Decision Records (ADRs)](adr/README.md): Rationale behind foundational technical choices.

### 🧩 Subsystem Reference
* [Core](subsystems/core.md) | [Platform](subsystems/platform.md) | [Math](subsystems/math.md) | [Input](subsystems/input.md)
* [Renderer](subsystems/renderer.md) | [UI](subsystems/ui.md) | [Debug](subsystems/debug.md)
* [ECS](subsystems/ecs.md) | [Physics (2D)](subsystems/physics.md) | [Scripting (Lua)](subsystems/scripting.md) | [Audio & Serialization](subsystems/audio_serialization.md)
