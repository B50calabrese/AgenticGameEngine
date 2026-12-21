# Tutorial 04: Lua Tileset, Autotiling, ECS Colliders & 2D Lighting

* **Source**: [`demos/tutorials/04_tilemap_and_lighting/main.cpp`](../../demos/tutorials/04_tilemap_and_lighting/main.cpp), [`dungeon_tileset.lua`](../../demos/tutorials/04_tilemap_and_lighting/dungeon_tileset.lua)
* **Run**: `make tut-04` | Headless: `./build/demos/tut_04_tilemap_and_lighting --frames 5`

This tutorial teaches how to define a tileset in a `.lua` data script, load it via `TilesetLoader`, apply 4-bit cardinal autotiling (`ApplyAutotiling`), attach an ECS `engine::ecs::TilemapComponent` whose merged `BoxCollider2DComponent` walls are synced automatically by `engine::ecs::TilemapSystem`, and layer `LightRenderer2D` point lights over the lit dungeon.

---

## 1. Pipeline Overview

```mermaid
flowchart LR
    Lua["dungeon_tileset.lua"] --> Loader["TilesetLoader::LoadFromFile()"]
    Loader --> Tileset["engine::renderer::tilemap::Tileset"]
    Tileset --> Apply["tm.map.ApplyTileset(tileset)"]
    Apply --> Auto["ApplyAutotiling(&tm.map, tileset)"]
    Auto --> Sync["ecs::TilemapSystem::SyncAllDirtyColliders()"]
    Auto --> RenderMap["ecs::TilemapSystem::Render(registry)"]
    Lights["PointLight2DComponent entities"] --> Lightmap["LightRenderer2D::RenderLightmap()"]
    Lightmap --> Composite["RenderMap + Player -> LightRenderer2D::CompositeMultiply()"]
    Sync --> Physics["StepPhysics2D(registry, dt)"]
```

---

## 2. Step-by-Step Implementation

### Step 1: Author a `.lua` Tileset Definition
Keep tile metadata, colors, solid flags, and 4-bit cardinal autotile masks data-driven in `dungeon_tileset.lua` (see [Lua Tileset Data Schema](../guides/lua_scripting_reference.md#4-lua-tileset-data-definitions-tilesetloader)):

```lua
return {
  name = "dungeon_tutorial",
  tile_size = 48,
  columns = 4,
  rows = 2,
  solid_tiles = { 1, 3, 4, 5, 6 },
  tile_colors = {
    [0] = { 0.20, 0.23, 0.29, 1.0 }, -- Floor
    [2] = { 0.16, 0.42, 0.68, 1.0 }, -- Walkable water
    [3] = { 0.54, 0.57, 0.65, 1.0 }, -- Isolated wall pillar
    [4] = { 0.44, 0.49, 0.58, 1.0 }, -- Horizontal wall (E/W)
    [5] = { 0.40, 0.44, 0.54, 1.0 }, -- Vertical wall (N/S)
    [6] = { 0.52, 0.55, 0.64, 1.0 }, -- Corner / T / junction wall
  },
  autotiles = {
    [1] = {
      default_tile = 6,
      masks = { [0] = 3, [2] = 4, [8] = 4, [10] = 4, [1] = 5, [4] = 5, [5] = 5 },
    },
  },
}
```

### Step 2: Load the Tileset, Populate an ECS `TilemapComponent`, and Run Autotiling
Load `dungeon_tileset.lua` with `TilesetLoader::LoadFromFile`, attach `engine::ecs::TilemapComponent` to a world entity, apply the tileset, paint base walls (`kTileWallBase = 1`) and floor/water tiles, and run `ApplyAutotiling(&tm.map, tileset_)`:

```cpp
engine::renderer::tilemap::TilesetLoadOptions load_opts;
load_opts.load_texture = false;

std::string load_error;
engine::renderer::tilemap::TilesetLoader::LoadFromFile(
    "demos/tutorials/04_tilemap_and_lighting/dungeon_tileset.lua", &tileset_, &load_error,
    load_opts);

tilemap_entity_ = registry_.CreateEntity();
registry_.AddComponent<engine::ecs::Transform2DComponent>(tilemap_entity_,
                                                         engine::math::Vector2(0.0f, 0.0f));
auto& tm = registry_.AddComponent<engine::ecs::TilemapComponent>(tilemap_entity_);
tm.map.Resize(20, 11, kTileFloor);
tm.map.ApplyTileset(tileset_);

// ... populate walls with kTileWallBase and water with kTileWater ...

engine::renderer::tilemap::ApplyAutotiling(&tm.map, tileset_);
baked_collider_count_ = engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);
```

Because `ApplyAutotiling` evaluates cardinal neighbors from a snapshot of the initial tile grid before mutating cells, wall variants never cascade unexpectedly mid-pass. And because `kTileWater` is excluded from `solid_tiles`, the player walks freely over water while greedy merged `BoxCollider2DComponent` entities block solid walls. Toggle `C` at runtime to inspect `tm.baked_collider_entities`.

### Step 3: Attach `PointLight2DComponent` & Composite the Lightmap
Attach `PointLight2DComponent` to entities with a `Transform2DComponent` (a warm torch on the player and a stationary cyan crystal). Initialize `LightRenderer2D` in `OnInit()` and render in this order inside `OnRender()`:

```cpp
// 1. Render off-screen lightmap FBO first (unbinds back to FBO 0 when done)
light_renderer_.Resize(w, h);
engine::ecs::Lighting2DSystem::RenderLightmap(light_renderer_, view_proj, registry_);

// 2. Render ECS tilemaps + player into the target framebuffer
engine::renderer::hal::RenderCommand::SetViewport(0, 0, w, h);
engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
engine::ecs::TilemapSystem::Render(registry_);
// ... draw player quad ...
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

// 3. Multiply the lightmap over the lit world, then draw crisp debug overlays/HUD
light_renderer_.CompositeMultiply(width, height);
```

---

## 3. Key Invariants & Pitfalls
* **Call `RenderLightmap()` before binding another scene FBO**: `LightRenderer2D::RenderLightmap()` unbinds its FBO back to FBO `0` when finished. Always generate the lightmap before binding a post-processor FBO (or re-bind your target FBO before `CompositeMultiply()`).
* **Shut down `LightRenderer2D` in `OnShutdown()`**: Release the lightmap FBO and light shader while the OpenGL context is alive.
* **Let `engine::ecs::TilemapSystem` manage merged colliders**: Use `TilemapSystem::SyncColliders` / `SyncAllDirtyColliders` rather than manually creating one `BoxCollider2DComponent` per solid tile.

---

## 4. Suggested Exercises
1. Add a textured atlas PNG (`texture = "assets/..."`, `margin`, `spacing`, `half_texel_inset = true`) to `dungeon_tileset.lua` and enable `load_opts.load_texture = true`.
2. Add a `PostProcessor` (`kVignette` + `kBloom`) around the world pass just like `demos/tech/lighting_postprocess/main.cpp`.

**Next**: Explore the [Tech Demos](../README.md) or [Submodule Consumer Guide](../guides/submodule_guide.md).
