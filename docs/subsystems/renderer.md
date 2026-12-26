# Renderer Subsystem

The **Renderer** subsystem (`engine::renderer`) provides hardware-accelerated graphics capabilities for the Agentic Game Engine. It is architected across a platform-agnostic Hardware Abstraction Layer (HAL) and high-level 2D rendering systems:

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/renderer/`
* **Internal Source**: `src/engine/renderer/`
* **Tests**: `tests/renderer_test.cpp`, `tests/texture_test.cpp`, `tests/font_test.cpp`, `tests/m12_test.cpp`, `tests/m13_test.cpp`, `tests/lighting_postprocess_test.cpp`, `tests/tilemap_ecs_test.cpp`, `tests/tileset_test.cpp`, `tests/sprite_sheet_test.cpp`

---

## 1. Architecture & Layering

```text
┌───────────────────────────────────────────────────────────────┐
│                    Downstream Game / Demo                     │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│     High-Level: PrimitiveRenderer, RenderQueue, Camera2D,     │
│      Material2D, ParticleSystem, TilemapSystem, Font          │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│            Hardware Abstraction Layer (HAL)                   │
│   ┌──────────────┐  ┌──────────────┐  ┌───────────────────┐   │
│   │ VertexArray  │  │ VertexBuffer │  │    IndexBuffer    │   │
│   └──────────────┘  └──────────────┘  └───────────────────┘   │
│   ┌──────────────┐  ┌──────────────┐  ┌───────────────────┐   │
│   │    Shader    │  │ RenderCommand│  │    Framebuffer    │   │
│   └──────────────┘  └──────────────┘  └───────────────────┘   │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│           Platform Driver / OpenGL 3.3 Core Profile           │
│                   (GLAD Function Loader)                      │
└───────────────────────────────────────────────────────────────┘
```

---

## 2. Public API Surface

Public headers live exclusively in `include/engine/renderer/`:

| Header | Class / Struct | Description |
| :--- | :--- | :--- |
| `color.h` | `Color` | Normalized RGBA float representation `[0.0, 1.0]` with `FromRgba8`, `FromHex`, clamping arithmetic, and color presets (`Red()`, `Cyan()`, etc.). |
| `buffer.h` | `VertexBuffer`, `IndexBuffer`, `BufferLayout` | RAII GPU buffer interfaces with dynamic memory upload and automatic stride/offset calculation. |
| `vertex_array.h` | `VertexArray` | VAO state binding vertex buffers with attribute pointers and index buffer. |
| `shader.h` | `Shader` | GLSL program compilation, linking, and uniform dispatch (`SetInt`, `SetFloat`, `SetFloat2`, `SetFloat3`, `SetFloat4`, `SetMat4`). |
| `texture.h` | `Texture2D`, `TextureSpecification`, `TextureFilter`, `TextureWrap` | 2D GPU texture abstraction supporting procedural memory upload (`SetData`), image file loading (`stb_image`), and `TextureFilter::kNearest`/`kLinear` + `TextureWrap::kClampToEdge`/`kRepeat` options. |
| `framebuffer.h` | `Framebuffer`, `FramebufferSpecification` | Off-screen render target (FBO) abstraction for render-to-texture, picture-in-picture cameras, post-processing, and editor viewports (`REND-05`). |
| `material.h` | `Material2D`, `MaterialPreset` | Reusable 2D shader material with typed uniform overrides, 6 built-in presets, batch-flush switching (`PrimitiveRenderer::SetMaterial`), and fragment shader hot-reload (`REND-06`). |
| `particle_system.h` | `Particle`, `ParticleEmitterConfig`, `ParticleEmitterComponent`, `ParticleSystem` | Pooled zero-allocation 2D particle emitters (burst + continuous) with hierarchy-aware world emission (`REND-07`). |
| `tilemap.h` | `TileColliderRect`, `TileLayer`, `Tilemap`, `BakeTilemapColliders`, `RenderTilemap`, `ComputeCardinalMask`, `ApplyAutotiling` | Standalone 2D grid & ordered multi-layer (`TileLayer`) tilemap value type (`InBounds`, `Fill`, `Clear`, `TryGetTile`, `AddLayer`, `GetTileFlags`, `WorldToTile`, `TileToWorld`), `Tileset` integration (`ApplyTileset`), snapshot-based 4-bit autotiling, batched rendering, and flag/shape-aware greedy AABB collider baking (`REND-08`; ECS wrapper in `ecs/tilemap_component.h`). |
| `tileset.h` | `TileCollisionShape`, `TileFlagBits`, `TileMetadata`, `AutotileMask`, `AutotileRule`, `Tileset` | Tileset atlas UV slicing (margin, spacing, half-texel inset), per-tile collision/flag/tint metadata, and 4-bit cardinal autotile rule lookup. |
| `tileset_loader.h` | `TilesetLoadOptions`, `TilesetLoader` | Sandboxed `.lua` tileset definition loader resolving file and texture paths via `AssetManager::ResolvePath` / `AssetManager::GetTexture` without Lua header leakage. |
| `camera_2d.h` | `Camera2DComponent`, `Camera2DSystem` | First-class 2D camera with smooth damped deadzone follow, world bounds clamping, zoom, trauma screen shake, `GetViewProjection`, and `ScreenToWorld`/`WorldToScreen` (`REND-09`). |
| `sprite_animation.h` | `SpriteFrame`, `SpriteAnimation` | Uniform grid or non-uniform `SpriteFrame` sprite-sheet clips with `flip_x`/`flip_y`, per-frame durations, `"anim_frame"` event triggers, completion detection (`finished` / `just_finished`), and `next_clip` auto-transitions (`REND-10`). |
| `composite_sprite.h`, `socket_rig.h`, `visual_catalog.h`, `composite_sprite_renderer.h` | `CompositeSprite`, `RigRegistry`, `VisualCatalog`, `BuildCompositeDrawList` | ECS-agnostic layered sprite composition, data-driven direction draw orders, socket tracking, 64-bit depth keys, `palette_id` pass-through, and stateless `CompositeQuad` draw-list emission. |
| `render_command.h` | `RenderCommand`, `BlendMode` | Low-level context initialization (GLAD), clear color, viewport, `SetBlendMode` (`kAlpha`, `kAdditive`, `kMultiply`, `kNone`), and indexed/line draw execution. |
| `lighting_2d.h` | `PointLight2DComponent`, `PointLight2D`, `LightRenderer2D` | Off-screen 2D lightmap FBO renderer with ambient darkness, additive radial point lights, multiplicative scene compositing, and CPU attenuation helpers (`REND-11`). |
| `post_processor.h` | `PostProcessEffect`, `PostProcessPass`, `PostProcessor` | Ping-pong FBO fullscreen post-processing chain (`kVignette`, `kBloom`, `kCrt`, `kChromaticAberration`, `kScreenFade`, `kColorGrade`) + custom `Material2D` passes, including `EndSceneAndPresent(target_x, target_y, target_width, target_height)` for letterboxed virtual-resolution viewports (`REND-11`). |
| `primitive_renderer.h` | `PrimitiveRenderer`, `SpriteDrawParams` | Batched 2D geometry & textured quad renderer (up to 16 texture slots per batch) with `SpriteDrawParams` (`flip_x`, `flip_y`, `pivot`, `anchor_at_pivot`), frame statistics, and material switching. |
| `render_queue.h` | `RenderQueue` | Z-sorted submission queue (including `SubmitTexturedQuad(..., SpriteDrawParams, z)`) that orders draw calls back-to-front before flushing through `PrimitiveRenderer`. |
| `font.h` | `Font`, `GlyphMetrics` | TrueType font loading (`stb_truetype` RGBA8 glyph atlas) and horizontal or rotated string rendering (`DrawString`). |
| `render25d/` (`camera_3d.h`, `static_mesh_3d.h`, `billboard_renderer.h`) | `Camera3D`, `StaticMesh3D`, `Vertex3D`, `FogConfig`, `BillboardRenderer`, `BillboardMode`, `ComputeBillboardCorners` | Opt-in 2.5D perspective rendering (`engine::renderer::render25d`, umbrella `include/engine/render25d.h`) preserving 2D defaults on exit. |

---

## 3. Data-Oriented Batching Strategy

`PrimitiveRenderer` implements data-oriented batching:
* **Preallocated Memory**: Pre-allocated CPU vertex buffers with pre-calculated quad indices `(0, 1, 2, 2, 3, 0)` eliminate heap allocation churn during the game loop.
* **Unified Geometry**: Triangles are submitted as quads and batch alongside textured and colored quads into minimal draw calls.
* **Arbitrary Thickness Lines**: Drawn as oriented quads with computed normals, ensuring cross-platform line thickness support without relying on deprecated `glLineWidth`.
* **Zero Vendor Leakage**: Downstream consumers never include GLAD, OpenGL, or GLFW headers.

---

## 4. Off-Screen Framebuffer HAL (`REND-05`)

`include/engine/renderer/hal/framebuffer.h` defines the platform-agnostic `Framebuffer` interface:

- **`FramebufferSpecification`**: `{ std::uint32_t width = 1280; std::uint32_t height = 720; bool swap_chain_target = false; }`.
- **Factory & Lifecycle**: `Framebuffer::Create(spec)` allocates an `RGBA8` color texture attachment and a depth/stencil attachment.
- **Methods**:
  - `Bind()` / `Unbind()` — switches between the FBO and default backbuffer (FBO `0`). Callers should restore the main viewport via `RenderCommand::SetViewport(...)` after `Unbind()`.
  - `Resize(width, height)` — recreates attachments at new dimensions.
  - `GetColorAttachmentRendererId()` — returns the GPU texture ID of the RGBA8 color attachment.
  - `GetColorAttachmentTexture()` — returns a `std::shared_ptr<Texture2D>` view wrapping the color attachment so it can be drawn directly with `PrimitiveRenderer::DrawTexturedQuad(...)`.
  - `GetSpecification()` / `IsComplete()` — inspects dimensions and completeness.

---

## 5. First-Class 2D Camera (`REND-09`, `camera_2d.h`)

`Camera2DComponent` attaches a 2D camera to an ECS entity (`target = engine::ecs::kNullEntity` by default):

* **Transform & Viewport**: `Vector2 position`, `float zoom = 1.0f`, `float viewport_width = 960.0f`, `float viewport_height = 540.0f`.
* **Target Follow & Deadzone**: `EntityId target`, `float follow_smoothing = 8.0f`, `Vector2 deadzone{40.0f, 30.0f}`.
* **Bounds Clamping**: `bool clamp_to_bounds = false`, `Vector2 bounds_min{0.0f, 0.0f}`, `Vector2 bounds_max{2000.0f, 2000.0f}`.
* **Trauma Screen Shake**: `float trauma = 0.0f`, `float trauma_decay = 1.8f`, `float max_shake_offset = 14.0f`, `AddTrauma(float amount)`.
* **`Camera2DSystem` Static API**:
  - `Update(engine::ecs::Registry& registry, float dt)`
  - `Matrix4 GetViewProjection(const Camera2DComponent& cam)`
  - `Vector2 ScreenToWorld(const Camera2DComponent& cam, const Vector2& screen_pos)` *(bottom-left origin `[0..W, 0..H]`)*
  - `Vector2 WorldToScreen(const Camera2DComponent& cam, const Vector2& world_pos)`

---

## 6. 2D Materials, Particles, Tilemaps & Multi-Row Sprite Animation

### A. `Material2D` & Batch-Flush Switching (`REND-06`, `material.h`)
* **Presets (`MaterialPreset`)**:
  - `Default` — standard textured/colored batch shader.
  - `HitFlash` — `u_FlashAmount` (`[0..1]`), `u_FlashColor` (`Color`).
  - `Outline` — `u_OutlineColor` (`Color`), `u_OutlineThickness` (`float`).
  - `Grayscale` — `u_Intensity` (`[0..1]`).
  - `Dissolve` — `u_Threshold` (`[0..1]`), `u_EdgeColor` (`Color`).
  - `WaveDistort` — `u_Time` (`float`), `u_Amplitude` (`float`), `u_Frequency` (`float`).
* **Key API**:
  - `Material2D::CreatePreset(MaterialPreset)` / `Material2D::CreateFromFragmentFile(fragment_path, name = "")`
  - Uniform setters/getters: `SetFloat`, `SetFloat2`, `SetColor`, `SetInt`, `GetFloat`, `GetInt`
  - `ReloadIfModified()` — checks file modification timestamp on file-backed fragment shaders and recompiles automatically.
  - `PrimitiveRenderer::SetMaterial(material)` / `PrimitiveRenderer::ResetMaterial()` — flushes pending geometry only when the active material changes, preserving batching across consecutive draws sharing a material.

### B. Pooled 2D Particles (`REND-07`, `particle_system.h`)
* `ParticleEmitterComponent` embeds a pre-allocated `std::vector<Particle> pool` sized to `config.max_particles` (default `256`), supporting continuous `emit_rate`, on-demand `EmitBurst(count)`, gravity, size/color interpolation, and deterministic per-emitter PRNG (`rng_state`).
* `ParticleSystem::Update(registry, dt)` and `ParticleSystem::Render(registry)` emit from `WorldTransform2DComponent` when attached to ECS hierarchies (falling back to `Transform2DComponent`).

### C. Grid & Multi-Layer Tilemaps, Tilesets & Flag-Aware Collider Baking (`REND-08`, `tilemap.h`, `tileset.h`, `tileset_loader.h`)
* **`Tileset` (`tileset.h`)**: Reusable atlas definition supporting pixel-exact `ComputeTileUV` (by `tile_id` or `(col, row)`, optional `margin`, `spacing`, `texture_width`/`texture_height`, and `half_texel_inset`), bounds/grid helpers (`GetTileCount`, `IsValidCell`, `IsValidTile`, `TileIdToGrid`, `GridToTileId`), per-tile `TileMetadata` (`name`, `solid`, `TileFlagBits` (`kSolid`, `kOneWay`, `kHazard`, `kTrigger`, `kClimbable`), `collision_layer`, `collision_mask`, `collision_shape`, custom collider bounds, `tint`), and 4-bit `AutotileMask` / `AutotileRule` resolution.
* **`TilesetLoader` (`tileset_loader.h`)**: Loads `.lua` tileset scripts via `LoadFromFile(path, &out_tileset, &out_error, options)` and `LoadFromString(...)` inside a sandboxed RAII Lua 5.4 VM (`base`, `math`, `table`, `string` only), resolving asset paths through `AssetManager::ResolvePath` and `AssetManager::GetTexture` while leaving `*out_tileset` untouched on error.
* **Standalone `Tilemap` & `TileLayer` (`tilemap.h`)**: Supports both single-layer grids (`InBounds`, `Resize`, `Fill`, `Clear`, `SetTile`, `GetTile`, `TryGetTile`, `IsSolid`, `WorldToTile`, `TileToWorld`, `GetWorldSize`) and ordered `TileLayer` stacks (`AddLayer`, `GetLayer`, `SetLayerTile`, `GetLayerTile`, `GetTileFlags`, `HasTileFlag`, per-layer `z_order`, `offset`, `visible`, `collidable`, `collision_layer`/`mask`), optional `tileset_def` (`ApplyTileset`), `solid_tiles`, `tile_flags`, and per-tile `tile_colors` fallback (`using TilemapComponent = Tilemap;` retained as compatibility alias).
* `ComputeCardinalMask(map, x, y, match_tile_id)` and `ApplyAutotiling(&map, tileset)` resolve autotile variants across single-layer and multi-layer grids from an immutable snapshot so neighbor mutations do not cascade.
* `RenderTilemap(map, origin)` renders visible layers sorted by `z_order` in a single `PrimitiveRenderer` batch (using `tileset_def->ComputeTileUV(...)` and per-tile `tint` when set) with zero per-frame heap allocations; `BakeTilemapColliders(map, origin)` greedily merges adjacent cells sharing matching layer/mask/flag/shape/trigger metadata (emitting individual rects for `kCustomBox` tiles).
* For ECS entity attachment and automatic static `BoxCollider2DComponent` synchronization, see `engine::ecs::TilemapComponent` and `engine::ecs::TilemapSystem` in [ECS Subsystem](ecs.md).

### D. Sprite Sampling, Pivots & Non-Uniform `SpriteAnimation` (`REND-10`, `texture.h`, `primitive_renderer.h`, `sprite_animation.h`)
* **Pixel-Art Sampling (`texture.h`, `asset_manager.h`)**: Pass `TextureSpecification{filter = TextureFilter::kNearest, wrap = TextureWrap::kClampToEdge, generate_mips = false}` to `Texture2D::Create(path, spec)` or `AssetManager::GetTexture(path, spec)`. Non-default sampler variants occupy distinct cache keys and separate batch texture slots cleanly.
* **Flipping & Pivots (`SpriteDrawParams`)**: Pass `SpriteDrawParams{uv_min, uv_max, pivot, rotation_radians, tint, flip_x, flip_y, anchor_at_pivot}` to `PrimitiveRenderer::DrawTexturedQuad(...)` or `RenderQueue::SubmitTexturedQuad(..., params, z)`.
* **Uniform & Non-Uniform `SpriteAnimation`**: Supports both uniform multi-row sheets (`frame_count`, `row`, `total_rows`) and explicit `std::vector<SpriteFrame> frames` entries with custom `(uv_min, uv_max)`, per-frame `duration`, `flip_x`/`flip_y`, and `event_name` triggers recorded into `triggered_events` (`emit_unnamed_frame_events` optional).
* Non-looping clips (`loop = false`) set `finished = true` and single-frame `just_finished = true` on completion, and can specify `next_clip` for automatic transitions driven by `engine::ecs::AnimationSystem` (see [ECS Subsystem](ecs.md)).

### E. ECS-Agnostic Composite Sprites (`composite_sprite.h`, `socket_rig.h`, `visual_catalog.h`, `composite_sprite_renderer.h`)
* **Plain-Data Layered State (`CompositeSprite`, `LayerSlot`)**: Trivially copyable value type holding up to `kMaxCompositeLayers` (`16`) slots supporting `SlotBindingMode::kSyncedSheet` (synchronized multi-direction sheets) and `SlotBindingMode::kSocketSprite` (frame-tracked socket attachments), plus `palette_id` pass-through and clamped `z_bias` (`[-16, +16]`).
* **Data-Driven Rigs & Visual Catalogs**: `RigRegistry` loads `*.sockets.json` and converts top-left socket pixels once at load into OpenGL Y-up offsets relative to `foot_pivot_px`; `VisualCatalog` loads `*.atlas.json` + `visual_catalog.json` and powers `EquipVisual` / `EquipVisualByName`, `UnequipLayer`, and `SetAnimation`.
* **Zero-Allocation Draw List (`BuildCompositeDrawList`, `SubmitCompositeQuads`)**: Emits `CompositeQuad` entries ordered by atomic 64-bit `(quantized_world_depth << 8) | sub_layer` keys without heap allocations on pre-reserved buffers, plus `QuerySocketTransform` for gameplay/VFX origins. See [Composite Sprites & Packing Guide](../guides/composite_sprites_and_packing.md) and optional `engine::ecs::CompositeSpriteComponent`.

---

## 7. Usage Examples

### Basic 2D Batch & Camera2D World Rendering
```cpp
#include <engine/engine.h>

// In Application::OnUpdate(float dt):
engine::ecs::Camera2DSystem::Update(registry, dt);
const auto& cam = registry.GetComponent<engine::ecs::Camera2DComponent>(cam_entity);
const auto mouse_screen = engine::input::Input::GetMousePositionBottomLeft(cam.viewport_height);
const auto mouse_world = engine::ecs::Camera2DSystem::ScreenToWorld(cam, mouse_screen);
(void)mouse_world;

// In Application::OnRender(float width, float height):
engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(
    engine::ecs::Camera2DSystem::GetViewProjection(cam));
engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
    {100.0f, 100.0f}, {200.0f, 150.0f}, engine::renderer::draw2d::Color::Red());
engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
    {480.0f, 270.0f}, 60.0f, engine::renderer::draw2d::Color::Cyan());
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
```

### Material2D, Particles & Tilemap Rendering
```cpp
auto hit_flash = engine::renderer::draw2d::Material2D::CreatePreset(
    engine::renderer::draw2d::MaterialPreset::HitFlash);
hit_flash->SetFloat("u_FlashAmount", 0.75f);

engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
engine::renderer::tilemap::TilemapSystem::Render(tilemap, {64.0f, 70.0f});

engine::renderer::draw2d::PrimitiveRenderer::SetMaterial(hit_flash);
engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
    {400.0f, 220.0f}, {64.0f, 64.0f}, sprite_tex, uv_min, uv_max);
engine::renderer::draw2d::PrimitiveRenderer::ResetMaterial();

engine::ecs::ParticleSystem::Render(registry);
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
```

### Textures, Z-Sorted `RenderQueue` & TrueType `Font`
```cpp
auto sprite = engine::assets::AssetManager::GetTexture("assets/textures/card.png");
auto font = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 24);

engine::renderer::draw2d::RenderQueue queue;
queue.SubmitQuad({100.0f, 100.0f}, {200.0f, 150.0f},
                 engine::renderer::draw2d::Color::DarkGray(), /*z_index=*/0.0f);
queue.SubmitTexturedQuad({120.0f, 120.0f}, {128.0f, 128.0f}, sprite,
                         engine::renderer::draw2d::Color::White(), /*z_index=*/1.0f);
queue.Flush(engine::math::Matrix4::Orthographic(0.0f, 960.0f, 0.0f, 540.0f, -1.0f, 1.0f));

engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(960.0f, 540.0f);
if (font) {
  font->DrawString("Score: 100", {20.0f, 500.0f}, engine::renderer::draw2d::Color::White());
  font->DrawString("Rotated!", {480.0f, 270.0f}, engine::renderer::draw2d::Color::Yellow(), 0.25f);
}
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
```

### Off-Screen Render-to-Texture (`Framebuffer`)
```cpp
engine::renderer::hal::FramebufferSpecification fbo_spec;
fbo_spec.width = 320;
fbo_spec.height = 180;
auto fbo = engine::renderer::hal::Framebuffer::Create(fbo_spec);

if (fbo->IsComplete()) {
  fbo->Bind();
  engine::renderer::hal::RenderCommand::SetClearColor(engine::renderer::draw2d::Color(0.08f, 0.1f, 0.14f, 1.0f));
  engine::renderer::hal::RenderCommand::Clear();
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(320.0f, 180.0f);
  engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(160.0f, 90.0f, 40.0f, engine::renderer::draw2d::Color::Cyan());
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  fbo->Unbind();

  // Composite FBO color attachment onto the main backbuffer
  engine::renderer::hal::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(960.0f, 540.0f);
  engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
      {600.0f, 320.0f}, {320.0f, 180.0f}, fbo->GetColorAttachmentTexture());
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}
```

### 2D Point Lighting & Post-Processing (`LightRenderer2D`, `PostProcessor`)
```cpp
// Initialize once in OnInit()
engine::renderer::effects::LightRenderer2D light_renderer;
light_renderer.Initialize(960, 540);
light_renderer.SetAmbientColor({0.10f, 0.11f, 0.18f, 1.0f});

engine::renderer::effects::PostProcessor post_processor;
post_processor.Initialize(960, 540);
post_processor.AddPass(engine::renderer::effects::PostProcessEffect::kBloom);
post_processor.AddPass(engine::renderer::effects::PostProcessEffect::kVignette);

// Attach PointLight2DComponent to an entity
auto torch = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(torch, engine::math::Vector2(480.0f, 270.0f));
auto& light = registry.AddComponent<engine::ecs::PointLight2DComponent>(torch);
light.color = {1.0f, 0.72f, 0.35f, 1.0f};
light.radius = 220.0f;
light.intensity = 1.25f;

// Per-frame render pipeline (render lightmap before binding scene FBO)
const auto view_proj = engine::math::Matrix4::Orthographic(0.0f, 960.0f, 0.0f, 540.0f, -1.0f, 1.0f);
engine::ecs::Lighting2DSystem::RenderLightmap(light_renderer, view_proj, registry);

post_processor.BeginScene();
engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
// ... draw world sprites/tiles ...
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
light_renderer.CompositeMultiply(960.0f, 540.0f);
post_processor.EndSceneAndPresent(960, 540);

// Clean up before GL context teardown in OnShutdown()
light_renderer.Shutdown();
post_processor.Shutdown();
```

---

## 8. Demo Validation & Related ADRs

Run the renderer demos:
```bash
make tut-01           # demos/tutorials/01_hello_app (RenderQueue, SpriteAnimation, Font)
make tut-04           # demos/tutorials/04_tilemap_and_lighting (TilemapSystem + LightRenderer2D)
make tech-lighting    # demos/tech/lighting_postprocess (LightRenderer2D + PostProcessor)
make tech-visuals     # demos/tech/visuals_audio (Material2D, Particles, Tilemap, Animation)
make tech-ui-physics       # demos/tech/ui_camera_physics (Camera2D follow, shake, ScreenToWorld)
make tech-sprites-tilemaps # demos/tech/sprites_tilemaps (Nearest/Flip/Pivot Sprites, Multi-Layer Tilemap, SceneSerializer)
make tech-fps-25d         # demos/tech/fps_25d_sandbox (Opt-in 2.5D StaticMesh3D + BillboardRenderer + 2D HUD)
```
For automated headless testing:
```bash
./build/demos/tut_01_hello_app --frames 5
./build/demos/tut_04_tilemap_and_lighting --frames 5
./build/demos/tech_lighting --frames 5
./build/demos/tech_visuals_audio --frames 5
./build/demos/tech_ui_camera_physics --frames 5
./build/demos/tech_sprites_tilemaps --frames 5
./build/demos/tech_fps_25d_sandbox --frames 5
```

## v0.2.0 Nested Sub-Packages & `TextureAtlas`

All standalone Layer 1 renderer headers now live under 5 sub-packages with matching nested namespaces (with `[[deprecated]]` forwarding headers retained at `include/engine/renderer/*.h` for `0.2.x`; umbrella `include/engine/renderer.h`):

| Sub-Package | Namespace | Headers |
| :--- | :--- | :--- |
| `renderer/hal/` | `engine::renderer::hal` | `buffer.h`, `framebuffer.h`, `render_command.h`, `shader.h`, `texture.h`, `vertex_array.h` |
| `renderer/draw2d/` | `engine::renderer::draw2d` | `color.h`, `font.h`, `material.h`, `primitive_renderer.h`, `render_queue.h` |
| `renderer/effects/` | `engine::renderer::effects` | `lighting_2d.h`, `particle_system.h`, `post_processor.h` |
| `renderer/sprites/` | `engine::renderer::sprites` | `composite_sprite.h`, `composite_sprite_renderer.h`, `socket_rig.h`, `sprite_animation.h`, `texture_atlas.h`, `visual_catalog.h` |
| `renderer/tilemap/` | `engine::renderer::tilemap` | `tilemap.h`, `tileset.h`, `tileset_loader.h` |
| `renderer/render25d/` | `engine::renderer::render25d` | `camera_3d.h`, `static_mesh_3d.h`, `billboard_renderer.h` (opt-in umbrella: `include/engine/render25d.h`) |

### Opt-In 2.5D Extension (`engine::renderer::render25d`)

For multi-elevation textured level geometry and 2D sprites in 3D space without disturbing 2D defaults:
* **`RenderCommand` State Controls (`hal/render_command.h`)**: `SetDepthTest`, `SetDepthMask`, `SetCullFace`, `Is*Enabled()`, `ScopedDepthCullState` RAII guard, and defaulted `index_offset` parameter on `DrawIndexed(...)`. Depth testing remains **OFF by default** for 2D rendering.
* **`Camera3D` (`camera_3d.h`)**: Decoupled right-handed perspective camera (angles in radians, pitch clamped to `±89°`, `GetForward`, `GetRight`, `GetUp`, `GetFlatForward`, `GetViewProjectionMatrix`).
* **`StaticMesh3D` (`static_mesh_3d.h`)**: Move-only RAII static geometry builder (`Vertex3D`, `FogConfig`, `SubmeshSpan`, `AddQuad` CCW / `AddTriangle`, `Upload`, `Draw`) batching interleaved calls per texture.
* **`BillboardRenderer` (`billboard_renderer.h`)**: Move-only batched billboard renderer supporting `BillboardMode::kCylindrical` (upright `+Y`) and `BillboardMode::kSpherical` (camera-facing), opaque/cutout (`depthMask = true`, `u_AlphaCutoff = 0.1`) and back-to-front translucent (`depthMask = false`, `u_AlphaCutoff = 0.01`) passes, and pure math helper `ComputeBillboardCorners`. `End()` restores depth test OFF, depth mask ON, culling OFF, alpha blending, and unbinds shader/VAO.

* **`texture_atlas.h` (`engine::renderer::sprites`)**: `TextureAtlas` and `SpriteRegion` convert top-left pixel rects (`AddPixelRect` with optional `half_texel_inset`) to bottom-left OpenGL UVs for `PrimitiveRenderer::DrawRegion`.
* **`RenderCommand::Shutdown()`**: Deterministically resets graphics facade initialization state.
* **ECS-Coupled Systems Moved to Layer 2**: `Camera2D*`, `PointLight2DComponent`/`CollectLights`/`Lighting2DSystem`, and `ParticleEmitterComponent`/`ParticleSystem` live in `include/engine/ecs/`.

* **Related ADRs**:
  * [ADR 0004 - Rendering Primitives & HAL](../adr/0004-rendering-primitives-and-hardware-abstraction.md)
  * [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md)
  * [ADR 0014 - Responsive UI, Physics Queries & Camera2D](../adr/0014-responsive-ui-physics-queries-and-camera2d.md)
  * [ADR 0015 - Header Naming & ECS Wrapper Boundaries](../adr/0015-header-naming-and-ecs-wrapper-boundaries.md)
  * [ADR 0016 - Tileset Utilities & Sandboxed Lua Data Loader](../adr/0016-tileset-utilities-and-lua-data-loader.md)
  * [ADR 0017 - Texture Atlas, Layered Render Queue, and World-Space Materials](../adr/0017-texture-atlas-layered-queue-and-world-space-materials.md)
  * [ADR 0018 - ECS-Agnostic Composite Sprites & Packing Pipeline](../adr/0018-ecs-agnostic-composite-sprites-and-packing-pipeline.md)
  * [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
