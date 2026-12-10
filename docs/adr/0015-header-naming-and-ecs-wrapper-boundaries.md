# 0015: Public Header Naming Taxonomy & ECS Wrapper Boundaries

* **Status**: Accepted
* **Date**: 2026-12-10
* **Author(s)**: Systems Agent
* **Deciders**: Engine Architecture Review

## Context and Problem Statement

An audit of `include/engine/` revealed a naming and boundary mismatch between standalone value/utility types and true ECS types that operate on `engine::ecs::Registry`:

1. `include/engine/renderer/tilemap.h` named its standalone grid struct `TilemapComponent` and its stateless helper class `TilemapSystem`, even though neither touched `engine::ecs::Registry` or ECS entities.
2. `include/engine/ui/rect.h` named its layout computation function `AnchorRect(...)`, which reads like a struct/type name rather than a verb-prefixed computation helper.
3. True ECS components and systems tied to rendering (`Camera2DComponent`/`Camera2DSystem`, `ParticleEmitterComponent`/`ParticleSystem`, `PointLight2DComponent`) live in `namespace engine::renderer`, making it ambiguous for users inspecting `include/engine/ecs/` to discover all available ECS components.

## Considered Options

* **Option 1: Keep all types in `engine::renderer` and hard-rename without compatibility aliases**
  * *Pros*: Zero alias clutter.
  * *Cons*: Breaks existing user/demo code and forces `engine::renderer` to depend on `engine::physics` / `BoxCollider2DComponent` if collider spawning is added.
* **Option 2: Separate standalone value types (`engine::renderer::Tilemap`) from explicit ECS wrappers (`engine::ecs::TilemapComponent` / `TilemapSystem`), introduce verb-prefixed UI helpers (`ComputeAnchoredRect`), and forward renderer ECS types into `engine::ecs` via explicit `using` declarations**
  * *Pros*: Clean separation of concerns (renderer owns rendering/baking algorithms without depending on ECS collider spawning; ECS owns entity/collider lifecycle), backwards-compatible via targeted aliases, and zero vendor header leakage or `using namespace`.
  * *Cons*: Requires documenting the distinction between `engine::renderer::Tilemap` (standalone grid) and `engine::ecs::TilemapComponent` (ECS-attached wrapper).

## Decision Outcome

Chosen option: **Option 2 — Separate Standalone Value Types from ECS Wrappers and Add Explicit `engine::ecs` Forwarding Aliases**, because it preserves renderer-to-ECS dependency layering while giving game developers unambiguous naming across every subsystem.

### Consequences

* **Positive**:
  * `engine::renderer::Tilemap` is an uncluttered standalone grid value type (`InBounds`, `Fill`, `Clear`, `TryGetTile`, `WorldToTile`, `TileToWorld`, `GetWorldSize`) with free helpers `BakeTilemapColliders` and `RenderTilemap`.
  * `engine::ecs::TilemapComponent` + `engine::ecs::TilemapSystem` attach a `Tilemap` to ECS transforms (`WorldTransform2DComponent` / `Transform2DComponent`) and automatically synchronize static `BoxCollider2DComponent` entities.
  * `include/engine/ecs/render_components.h` lets consumers address `engine::ecs::Camera2DComponent`, `ParticleEmitterComponent`, `PointLight2DComponent`, and `TilemapComponent` uniformly under `engine::ecs`.
  * `engine::ui::ComputeAnchoredRect` clarifies intent while `AnchorRect` preserves backwards compatibility.
* **Negative**:
  * Temporary compatibility aliases (`engine::renderer::TilemapComponent = Tilemap`, `engine::ui::AnchorRect`) remain in headers until a future major cleanup.
* **Compliance**:
  * Verified by `tests/tilemap_ecs_test.cpp`, `tests/m12_test.cpp`, `tests/ui_test.cpp`, zero `using namespace` in `include/engine/`, and zero vendor header leakage.
