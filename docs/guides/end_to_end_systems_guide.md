# Tutorial 05: End-to-End Production Systems Architecture

This guide walks through how the major subsystems of **AgenticGameEngine** fit together in a complete game architecture: deterministic fixed-timestep simulation, `SceneManager` transitions, `Hierarchy` + `EntityEvents`, `SpriteAnimation` + `AnimationSystem`, multi-layer `Tilemap` + greedy collider baking, `LightRenderer2D` + `PostProcessor`, Lua hot-reload, `SceneSerializer`, and offline `age_cli` tooling.

> **Reference Implementations**: See [`demos/tech/sprites_tilemaps/main.cpp`](../../demos/tech/sprites_tilemaps/main.cpp), [`demos/tutorials/04_tilemap_and_lighting/main.cpp`](../../demos/tutorials/04_tilemap_and_lighting/main.cpp), and [`demos/tech/lighting_postprocess/main.cpp`](../../demos/tech/lighting_postprocess/main.cpp).

---

## 1. Fixed-Timestep `Application` & `SceneManager` Lifecycle

Subclass `engine::app::Application` ([application.h](../../include/engine/app/application.h)) and enable the built-in `SceneManager` ([scene.h](../../include/engine/core/scene.h)) so physics and animation step deterministically (`OnFixedUpdate`) while rendering runs once per frame (`OnRender`):

```cpp
#include <engine/engine.h>

class GameApp : public engine::app::Application {
 public:
  explicit GameApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot("assets");
    auto& scenes = EnableSceneManager();
    scenes.RegisterScene("play", std::make_unique<GameplayScene>());
    scenes.SwitchTo("play");
  }
};

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "My Game";
  cfg.enable_audio = true;
  cfg.fixed_dt = 1.0f / 60.0f;
  cfg.max_frame_dt = 0.25f;
  cfg.max_fixed_steps_per_frame = 8;
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  GameApp app(std::move(cfg));
  return app.Run();  // Calls SceneManager::Shutdown() cleanly before GL teardown
}
```

---

## 2. Scene Entities: Hierarchy, Multi-Clip Sprites & Tilemaps

Inside `GameplayScene::OnEnter()`:

1. **Pixel-Art Sprites & Non-Uniform `SpriteAnimation`:**
   Load pixel art with `TextureFilter::kNearest`, attach `SpriteComponent` with named clips (`idle`, `attack`), and subscribe to `"anim_frame"` / `"anim_finished"` via `registry.Events()`.

   ```cpp
   engine::renderer::hal::TextureSpecification pixel_spec;
   pixel_spec.filter = engine::renderer::hal::TextureFilter::kNearest;
   pixel_spec.wrap = engine::renderer::hal::TextureWrap::kClampToEdge;
   pixel_spec.generate_mips = false;

   auto sheet = engine::assets::AssetManager::GetTexture("textures/hero_sheet.png", pixel_spec);
   auto hero = registry_.CreateEntity();
   registry_.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
   registry_.AddComponent<engine::ecs::Transform2DComponent>(hero, {160.0f, 160.0f});

   auto& sp = registry_.AddComponent<engine::ecs::SpriteComponent>(hero);
   sp.texture = sheet;
   sp.size = {48.0f, 48.0f};
   sp.pivot = {0.5f, 0.5f};

   engine::renderer::sprites::SpriteAnimation attack;
   attack.loop = false;
   attack.next_clip = "idle";
   attack.frames = {
       {{0.0f, 0.0f}, {0.25f, 0.5f}, 0.08f, ""},
       {{0.25f, 0.0f}, {0.50f, 0.5f}, 0.06f, "hit_window"},
   };
   sp.clips["attack"] = attack;

   registry_.Events().Subscribe(hero, "anim_frame", [](engine::ecs::EntityEvent& ev) {
     if (ev.payload == "hit_window") {
       // Spawn hitbox or emit damage
     }
   });
   ```

2. **Parent-Child Hierarchies & Lua Hot-Reload:**
   Attach child entities (weapon, torch light) via `engine::ecs::Hierarchy::SetParent(registry_, weapon, hero, false)` and attach a `ScriptComponent` pointing to a `.lua` file (`function on_create()` + `function on_update(dt)`). Remember `lua_.BindRegistry(&registry_)` and `lua_.RegisterEngineBindings()`.

3. **Tileset Loading, Multi-Layer Tilemaps & Greedy Colliders:**
   Load `.lua` tileset metadata safely via `TilesetLoader::LoadFromFile`, build `TileLayer` layers (`ground`, `hazards`, `decor`), and let `TilemapSystem::SyncAllDirtyColliders(registry_)` generate merged `BoxCollider2DComponent` entities:

   ```cpp
   engine::renderer::tilemap::Tileset tileset;
   std::string err;
   if (engine::renderer::tilemap::TilesetLoader::LoadFromFile("levels/dungeon_tileset.lua", &tileset, &err)) {
     auto level = registry_.CreateEntity();
     registry_.AddComponent<engine::ecs::Transform2DComponent>(level);
     auto& tm = registry_.AddComponent<engine::ecs::TilemapComponent>(level);
     tm.map.Resize(32, 18, -1);
     tm.map.ApplyTileset(tileset);
     const auto ground = tm.map.AddLayer("ground", 0.0f, /*collidable=*/true, -1);
     tm.map.SetLayerTile(ground, 4, 2, 1);
     tm.colliders_dirty = true;
   }
   engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);
   ```

---

## 3. Fixed-Step Update Order

Inside `GameplayScene::OnFixedUpdate(Timestep fixed_dt)`:

```cpp
const float dt = fixed_dt.GetSeconds();
engine::scripting::ScriptSystem::Update(registry_, lua_, dt);
engine::ecs::AnimationSystem::Update(registry_, dt);
engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);
engine::physics::StepPhysics2D(registry_, dt);
engine::ecs::TransformHierarchySystem::Update(registry_);
engine::ecs::Camera2DSystem::Update(registry_, dt);
registry_.FlushDestroyed();  // Always flush queued destroys outside views
```

---

## 4. Render Pipeline: `LightRenderer2D` + `PostProcessor`

Keep off-screen FBO passes cleanly ordered inside `OnRender()` ([lighting_2d.h](../../include/engine/renderer/effects/lighting_2d.h), [post_processor.h](../../include/engine/renderer/effects/post_processor.h)):

1. **Before `PostProcessor::BeginScene()`:** Render `engine::ecs::Lighting2DSystem::RenderLightmap(light_renderer_, vp, registry_)` (since `RenderLightmap` unbinds to FBO 0 when finished).
2. **Inside `post_processor_.BeginScene()`:**
   - `PrimitiveRenderer::BeginBatch(vp)` -> draw `TilemapSystem::Render(registry_)` and sorted world sprites -> `PrimitiveRenderer::EndBatch()`.
   - `light_renderer_.CompositeMultiply(viewport_w, viewport_h)` to multiply ambient darkness and additive point lights over the lit scene.
3. **Present:** Call `post_processor_.EndSceneAndPresent(target_w, target_h)` (or `EndSceneAndPresent(target_x, target_y, target_w, target_h)` to preserve letterboxed `ScaleMode` viewports) to run ping-pong passes (`kBloom`, `kVignette`, etc.) onto the backbuffer.
4. **Screen-Space UI:** Draw `UIContext` HUD (`BeginBatch(w, h)`) in bottom-left coordinates using `Input::GetMousePositionBottomLeft(h)`.
5. **Cleanup in `OnExit()` / `OnShutdown()`:** Call `light_renderer_.Shutdown()`, `post_processor_.Shutdown()`, and release `Texture2D`/`Font` handles before the OpenGL context closes.

---

## 5. Scene Serialization & Offline CLI Workflow

Persist or restore runtime state cleanly via `SceneSerializer`:

```cpp
engine::ecs::SceneSerializer::Save("levels/save1.scene", registry_);

engine::ecs::Registry loaded;
if (engine::ecs::SceneSerializer::Load("levels/save1.scene", loaded)) {
  engine::ecs::TilemapSystem::SyncAllDirtyColliders(loaded);  // Re-bakes colliders
}
```

Use `tools/age_cli/age_tool.py` ([tools/age_cli/README.md](../../tools/age_cli/README.md)) during authoring and CI:

```bash
# Convert sprite-sheet JSON rects to a .scene SpriteComponent snippet
python3 tools/age_cli/age_tool.py atlas-convert hero_atlas.json --format scene --standalone --out hero.scene

# Inspect tilemap layers and greedy collider reduction
python3 tools/age_cli/age_tool.py tilemap-inspect levels/save1.scene --ascii

# Generate a grounded Lua script
python3 tools/age_cli/age_tool.py scaffold-lua --name Hero --preset actor --out scripts/hero.lua

# Validate project manifest, scenes, asset paths, and Lua APIs
python3 tools/age_cli/age_tool.py validate project.age --asset-root . --strict
```
