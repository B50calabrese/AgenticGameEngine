# Coordinates, Texture UVs & Standalone vs. ECS Patterns

Reference guide for coordinate spaces, OpenGL texture UV conventions, and choosing between standalone primitives and ECS wrappers in `AgenticGameEngine`.

---

## 1. Coordinate Space Conventions

| Space | Origin | +Y Axis | Notes & Conversion |
| :--- | :--- | :--- | :--- |
| **World Space & Tilemaps** | Bottom-left `(0, 0)` | Up (`+Y` is up) | `Tilemap::TileToWorld(x, y)` and `ComputeCardinalMask()` orient North at `y + 1`, South at `y - 1`. |
| **Screen Rendering (`PrimitiveRenderer::BeginBatch(w, h)`)** | Bottom-left `(0, 0)` (`y_down = false`) | Up (`+Y` is up) | Passing `y_down = true` flips orthographic projection to top-left Y-down. |
| **UI Layout (`UIContext`, `Rect`, `ComputeAnchoredRect`)** | Bottom-left `(0, 0)` | Up (`+Y` is up) | `Anchor::TopLeft` places the rect at `parent.y + parent.height - size.y - pad`. |
| **Window Mouse Input (`Input::GetMousePosition()`)** | Top-left `(0, 0)` | Down (`+Y` is down) | Raw GLFW window pixels. Always convert via `Input::GetMousePositionBottomLeft(viewport_height)` before UI hit-testing or `Camera2DSystem::ScreenToWorld()`. |
| **Camera Screen/World** | Bottom-left `[0..W, 0..H]` | Up (`+Y` is up) | `Camera2DSystem::ScreenToWorld(cam, bottom_left_pos)` and `WorldToScreen(cam, world_pos)`. |

```cpp
// Converting mouse coordinates for UI or world picking:
const engine::math::Vector2 mouse_bl =
    engine::input::Input::GetMousePositionBottomLeft(viewport_height);
const engine::math::Vector2 mouse_world =
    engine::ecs::Camera2DSystem::ScreenToWorld(camera, mouse_bl);
```

---

## 2. Texture Loading & OpenGL UV Space (`stbi_set_flip_vertically_on_load(1)`)

`OpenGLTexture2D` calls `stbi_set_flip_vertically_on_load(1)` ([src/engine/renderer/opengl_texture.cpp](../../src/engine/renderer/opengl_texture.cpp)) so image rows upload from bottom (`v = 0.0f`) to top (`v = 1.0f`):

* `uv_min = {u0, v0}` is the **bottom-left** texel coordinate.
* `uv_max = {u1, v1}` is the **top-right** texel coordinate.

When converting a top-left pixel rectangle `(x, y, w, h)` inside a `(W, H)` sprite sheet:

```cpp
const float u0 = x / W;
const float u1 = (x + w) / W;
const float v0 = 1.0f - (y + h) / H;
const float v1 = 1.0f - y / H;
```

### Pixel-Art Sheets & Atlas Bleed Prevention
* Use `TextureSpecification` with `filter = TextureFilter::kNearest`, `wrap = TextureWrap::kClampToEdge`, and `generate_mips = false` via `AssetManager::GetTexture(path, spec)` ([include/engine/core/asset_manager.h](../../include/engine/core/asset_manager.h), [include/engine/renderer/texture.h](../../include/engine/renderer/texture.h)).
* For tilesets or non-uniform atlases, set `half_texel_inset = true` (`Tileset` / `TilesetLoader`, or `tools/age_cli/age_tool.py atlas-convert --half-texel-inset`) to inset UVs by `0.5 / W` and `0.5 / H`.

---

## 3. Standalone Value Types vs. Optional ECS Wrappers

Core math/data types do not depend on `engine::ecs::Registry`. Use standalone APIs for custom loops or tool code, and ECS wrappers when entities participate in hierarchy transforms, physics, or scene serialization:

| Domain | Standalone (No `Registry`) | ECS Wrapper (`engine::ecs::Registry`) |
| :--- | :--- | :--- |
| **Tilemaps** | `engine::renderer::tilemap::Tilemap`, `BakeTilemapColliders()`, `RenderTilemap()`, `TilesetLoader` | `engine::ecs::TilemapComponent`, `engine::ecs::TilemapSystem::Render()`, `SyncColliders()`, `SyncAllDirtyColliders()` |
| **Sprites & Animation** | `engine::renderer::sprites::SpriteAnimation`, `SpriteFrame`, `PrimitiveRenderer::DrawTexturedQuad(..., SpriteDrawParams)` | `engine::ecs::SpriteComponent`, `engine::ecs::AnimationSystem::PlayClip()` / `Update()` |
| **UI & Layout** | `engine::ui::Rect`, `ComputeAnchoredRect()` | `UIContext` immediate-mode widgets (`Panel`, `NineSlicePanel`, `Button`, `Slider`, `TextInput`) |
| **Serialization** | `engine::serialization::SaveState`, `ProjectManifest` | `engine::ecs::SceneSerializer::Save()` / `Load()` |

### Side-by-Side Example: Standalone vs. ECS Tilemap

```cpp
// Standalone (no Registry):
engine::renderer::tilemap::Tilemap map;
map.Resize(16, 10, -1);
map.tile_size = 32.0f;
map.solid_tiles.insert(1);
map.SetTile(2, 0, 1);
const auto colliders = engine::renderer::tilemap::BakeTilemapColliders(map, {0.0f, 0.0f});
engine::renderer::tilemap::RenderTilemap(map, {0.0f, 0.0f});

// ECS (with transform origin + auto-managed BoxCollider2DComponent entities):
auto map_entity = registry.CreateEntity();
registry.AddComponent<engine::ecs::Transform2DComponent>(map_entity);
auto& tm = registry.AddComponent<engine::ecs::TilemapComponent>(map_entity);
tm.map = std::move(map);
tm.colliders_dirty = true;
engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry);
engine::ecs::TilemapSystem::Render(registry);
```
