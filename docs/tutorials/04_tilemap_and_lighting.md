# Tutorial 04: Tilemap, Greedy Colliders & 2D Lighting

* **Source**: [`demos/tutorials/04_tilemap_and_lighting/main.cpp`](../../demos/tutorials/04_tilemap_and_lighting/main.cpp)
* **Run**: `make tut-04` | Headless: `./build/demos/tut_04_tilemap_and_lighting --frames 5`

This tutorial teaches how to build grid-based 2D levels using `TilemapComponent`, bake minimal merged AABB physics colliders via `TilemapSystem::BakeMergedColliders`, and layer `LightRenderer2D` point lights over the scene.

---

## 1. Pipeline Overview

```mermaid
flowchart LR
    Grid["TilemapComponent (20x11 grid, solid_tiles={1})"] --> Bake["TilemapSystem::BakeMergedColliders()"]
    Bake --> Colliders["Spawn ECS BoxCollider2DComponent walls"]
    Grid --> RenderMap["TilemapSystem::Render(tilemap_)"]
    Lights["PointLight2DComponent entities"] --> Lightmap["LightRenderer2D::RenderLightmap()"]
    Lightmap --> Composite["RenderMap + Player -> LightRenderer2D::CompositeMultiply()"]
    Colliders --> Physics["StepPhysics2D(registry_, dt)"]
```

---

## 2. Step-by-Step Implementation

### Step 1: Populate a `TilemapComponent` Grid
Configure `tile_size`, allocate the grid via `Resize(width, height, fill_tile)`, mark solid tile IDs in `solid_tiles`, and populate `tile_colors` (or assign a `tileset` `Texture2D` with `tileset_columns` / `tileset_rows`):

```cpp
tilemap_.tile_size = 48.0f;
tilemap_.Resize(20, 11, kTileFloor);
tilemap_.solid_tiles.insert(kTileWall);
tilemap_.tile_colors[kTileFloor] = engine::renderer::Color(0.20f, 0.23f, 0.29f, 1.0f);
tilemap_.tile_colors[kTileWall]  = engine::renderer::Color(0.45f, 0.48f, 0.56f, 1.0f);
tilemap_.tile_colors[kTileWater] = engine::renderer::Color(0.16f, 0.42f, 0.68f, 1.0f);
```

Because `kTileWater` is not in `solid_tiles`, the player can walk over water tiles while solid walls block movement.

### Step 2: Bake Greedy Merged Colliders into ECS
Calling `TilemapSystem::BakeMergedColliders(tilemap_)` merges adjacent solid tiles horizontally and vertically into minimal world-space `TileColliderRect` boxes—drastically cutting physics collision checks and preventing snagging on tile seams:

```cpp
baked_colliders_ = engine::renderer::TilemapSystem::BakeMergedColliders(tilemap_);
for (const auto& box : baked_colliders_) {
  const auto wall = registry_.CreateEntity();
  registry_.AddComponent<engine::ecs::Transform2DComponent>(
      wall, engine::math::Vector2(box.x, box.y));
  registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
      wall, engine::math::Vector2(box.width, box.height));
}
```

Toggle `C` in the running demo to inspect the green outlines of the merged boxes compared to individual tiles.

### Step 3: Attach `PointLight2DComponent` & Composite the Lightmap
Attach `PointLight2DComponent` to entities with a `Transform2DComponent` (a warm torch on the player and a stationary cyan crystal). Initialize `LightRenderer2D` in `OnInit()` and render in this order inside `OnRender()`:

```cpp
// 1. Render off-screen lightmap FBO first (unbinds back to FBO 0 when done)
light_renderer_.Resize(w, h);
light_renderer_.RenderLightmap(view_proj, registry_);

// 2. Render tilemap + player into the target framebuffer
engine::renderer::RenderCommand::SetViewport(0, 0, w, h);
engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
engine::renderer::TilemapSystem::Render(tilemap_);
// ... draw player quad ...
engine::renderer::PrimitiveRenderer::EndBatch();

// 3. Multiply the lightmap over the lit world, then draw crisp debug overlays/HUD
light_renderer_.CompositeMultiply(width, height);
```

---

## 3. Key Invariants & Pitfalls
* **Call `RenderLightmap()` before binding another scene FBO**: `LightRenderer2D::RenderLightmap()` unbinds its FBO back to FBO `0` when finished. Always generate the lightmap before binding a post-processor FBO (or re-bind your target FBO before `CompositeMultiply()`).
* **Shut down `LightRenderer2D` in `OnShutdown()`**: Release the lightmap FBO and light shader while the OpenGL context is alive.
* **Avoid per-tile collider entities**: Always pass `TilemapSystem::BakeMergedColliders()` results to ECS instead of creating one `BoxCollider2DComponent` per solid tile.

---

## 4. Suggested Exercises
1. Load a tileset PNG (`tilemap_.tileset = AssetManager::GetTexture(...)`, setting `tileset_columns` / `tileset_rows`) instead of solid `tile_colors`.
2. Add a `PostProcessor` (`kVignette` + `kBloom`) around the world pass just like `demos/tech/lighting_postprocess/main.cpp`.

**Next**: Explore the [Tech Demos](../README.md) or [Submodule Consumer Guide](../guides/submodule_guide.md).
