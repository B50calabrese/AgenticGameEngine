# ADR 0018: ECS-Agnostic Composite Sprites & Developer-First Packing Pipeline

* **Status**: Accepted
* **Date**: 2026-12-18
* **Author(s)**: Neon (Architect)
* **Deciders**: AgenticGameEngine Maintainers

## Context and Problem Statement

Games built on `AgenticGameEngine` need modular, layered 2D characters and articulated units (such as customizable armor sheets, cloaks, and frame-tracked weapon/shield sockets) without forcing every downstream project to adopt an Entity-Component-System (ECS) architecture or hand-author verbose pixel coordinates in JSON. Existing `SpriteAnimation` supports single-layer sprites, while `demos/games/emberkeep` showed the need for clean socket-based equipment, direction-aware layer ordering, palette ID pass-through, and messy raw sprite-sheet normalization.

## Considered Options

* **Option 1: ECS-First `CompositeSpriteComponent` + Ad-Hoc Sheet Scripts**
  * Tightly binds layered rendering to `engine::ecs::Registry` and leaves raw sprite cleanup/socket authoring as manual per-game scripts.
  * Rejected because games using OOP objects or contiguous pools cannot use it natively without ECS, and messy artist sheets still break alignment.
* **Option 2: Standalone C++17 Value-Type Module + Optional ECS Adapter + Unified `sprite_pack.py` CLI**
  * Core types (`CompositeSprite`, `LayerSlot`, `SocketRig`, `RigRegistry`, `VisualCatalog`, `BuildCompositeDrawList`) live under `include/engine/renderer/` as plain value types and stateless free functions with zero ECS includes or terminology.
  * Data is 100% rig-driven (directions, layers, socket marker RGB keys, draw orders loaded from JSON via a private minimal C++17 parser in `src/engine/renderer/`).
  * A thin, header-only adapter under `include/engine/ecs/composite_sprite_component.h` forwards ECS views to the core functions.
  * `tools/sprite_pipeline/sprite_pack.py` handles scaffolding (`init-rig`), dry-run diagnostics (`preview`), background stripping and island/grid/single normalization (`normalize`), socket + atlas packing (`pack`), one-shot registration (`equip`), and declarative rebuilds (`build`).

## Decision Outcome

Chosen option: **"Option 2: Standalone C++17 Value-Type Module + Optional ECS Adapter + Unified `sprite_pack.py` CLI"**, because it preserves `AgenticGameEngine`'s strict submodule isolation and optional-ECS philosophy while delivering zero-allocation draw-list emission (`CompositeQuad`), deterministic `(world_depth << 8) | sub_layer` sorting, and beginner-friendly raw-art-to-game tooling.

### Consequences

* **Positive**:
  * Non-ECS OOP loops, `std::vector` pools, and ECS registries share one identical, zero-allocation draw-list pipeline.
  * Zero third-party JSON library headers leak through `include/engine/`.
  * Developers and agents can scaffold rigs, diagnose messy sprite sheets with `preview`, normalize sprites, extract socket angles, and equip visuals reproducibly via `sprite_pack.json`.
* **Negative**:
  * Maintainers keep the private `mini_json` parser in `src/engine/renderer/` scoped strictly to the canonical manifest schemas.
* **Compliance**:
  * `git grep` verifies zero `engine/ecs` includes inside `include/engine/renderer/` or `src/engine/renderer/` composite files.
  * C++ unit tests (`tests/composite_sprite_test.cpp`) run independently of ECS and include an end-to-end CLI-to-C++ pipeline test.
