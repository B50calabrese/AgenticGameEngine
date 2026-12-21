# Architecture Decision Records (ADRs)

Architecture Decision Records capture important technical and design decisions, their context, and their consequences.

## Index of Records

* [0001 - Record Architecture Decisions](0001-record-architecture-decisions.md)
* [0002 - Submodule-Friendly Modern CMake and Makefile Architecture](0002-submodule-friendly-cmake-and-makefile.md)
* [0003 - Abstract Window Interface and GLFW Backend](0003-abstract-window-interface-and-glfw-backend.md)
* [0004 - 2D Rendering Primitives & Hardware Abstraction Layer](0004-rendering-primitives-and-hardware-abstraction.md)
* [0005 - Linear Algebra & Spatial Transform Primitives](0005-linear-algebra-and-transform-primitives.md)
* [0006 - Polling Input Architecture & Frame Timestep Clock](0006-polling-input-and-frame-timestep.md)
* [0007 - ECS Object Trees & Hierarchical Entity Events](0007-ecs-hierarchy-and-entity-events.md)
* [0008 - Sparse-Set ECS Architecture & Generational Entities](0008-sparse-set-ecs-architecture.md)
* [0009 - Embedded Lua 5.4 Scripting, Opaque VM Isolation & Per-Entity `_ENV` Sandboxes](0009-lua-scripting-and-ecs-bindings.md)
* [0010 - Lightweight Stateless 2D AABB Physics & Kinematics Model](0010-2d-physics-and-collision-model.md)
* [0011 - Line-Oriented Key-Value Serialization for Save States, Projects & Scenes](0011-scene-project-and-save-serialization.md)
* [0012 - Dual-Tier Immediate-Mode In-Game UI, Debug HUD & Editor Dear ImGui Isolation](0012-immediate-mode-ui-and-debug-overlay.md)
* [0013 - 2D Materials, Pooled Particles, Greedy Tilemaps, Multi-Row Animation & Miniaudio Mixer](0013-materials-particles-tilemaps-and-miniaudio.md)
* [0014 - Responsive UI Widgets, Physics Layers & Spatial Queries, and Camera2D](0014-responsive-ui-physics-queries-and-camera2d.md)
* [0015 - Public Header Naming Taxonomy & ECS Wrapper Boundaries](0015-header-naming-and-ecs-wrapper-boundaries.md)
* [0016 - Tileset Utilities & Sandboxed Lua Data Loader](0016-tileset-utilities-and-lua-data-loader.md)
* [0017 - ECS-Agnostic Composite Sprites & Developer-First Packing Pipeline](0017-ecs-agnostic-composite-sprites-and-packing-pipeline.md)
* [0018 - Texture Atlas, Layered Render Queue, and World-Space Materials](0018-texture-atlas-layered-queue-and-world-space-materials.md)
* [0019 - Repo-Wide Package Layering, Versioning & Agent Governance](0019-repo-wide-package-layering-versioning-and-governance.md)

## ADR Workflow

1. When facing a significant technical decision (API design, subsystem boundaries, external dependency, memory architecture), copy `template.md` to a new sequential file: `XXXX-title-in-kebab-case.md`.
2. The `systems` agent or lead architect drafts the Context and Decision.
3. Review with the user / orchestrator.
4. Mark status as `Accepted`, `Rejected`, or `Superseded`.
