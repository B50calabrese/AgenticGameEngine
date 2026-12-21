# Tutorial 01: Hello App, Assets & `RenderQueue`

* **Source**: [`demos/tutorials/01_hello_app/main.cpp`](../../demos/tutorials/01_hello_app/main.cpp)
* **Run**: `make tut-01` (or `make demo`) | Headless: `./build/demos/tut_01_hello_app --frames 5`

This tutorial builds your first interactive 2D application using `engine::app::Application`, asset caching, logical `Input` actions, Z-sorted `RenderQueue` geometry, and animated sprites.

---

## 1. Architecture & Frame Flow

```mermaid
flowchart LR
    Init["OnInit(): AssetManager::SetAssetRoot + Input::BindAction"] --> Update["OnUpdate(dt): Input::IsActionPressed + SpriteAnimation::Update"]
    Update --> Queue["OnRender(): RenderQueue::SubmitQuad -> Flush() (Z-sorted)"]
    Queue --> Batch["PrimitiveRenderer::BeginBatch -> DrawTexturedQuad + Font::DrawString -> EndBatch"]
```

---

## 2. Step-by-Step Implementation

### Step 1: Subclass `engine::app::Application`
`Application` handles window creation, OpenGL/GLAD initialization, `PrimitiveRenderer` setup, `Input::Update()` edge tracking, delta-time calculation, and deterministic shutdown.

```cpp
class HelloAppTutorial : public engine::app::Application {
 public:
  explicit HelloAppTutorial(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override { ... }
  void OnUpdate(float dt) override { ... }
  void OnRender(float width, float height) override { ... }
  void OnShutdown() override { ... }
};
```

In `main()`, configure `AppConfig` and parse `--frames N` automatically:

```cpp
engine::app::AppConfig config;
config.title = "Tutorial 01 - Hello App, Assets & RenderQueue";
config.width = 960;
config.height = 540;
config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

HelloAppTutorial app(std::move(config));
return app.Run();
```

### Step 2: Configure `AssetManager` & Bind Logical Actions
Set the asset root once at startup so textures and fonts resolve relative to your project root, then bind named actions instead of hardcoding raw keys inside `OnUpdate()`:

```cpp
engine::assets::AssetManager::SetAssetRoot(".");
hero_tex_ = engine::assets::AssetManager::GetTexture("demos/assets/hero_run.png");
font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

hero_anim_.frame_count = 4;
hero_anim_.fps = 8.0f;

engine::input::Input::ClearActions();
engine::input::Input::BindAction("move_left", {engine::input::KeyCode::A, engine::input::KeyCode::Left});
engine::input::Input::BindAction("move_right", {engine::input::KeyCode::D, engine::input::KeyCode::Right});
```

### Step 3: Poll Actions & Step Animation in `OnUpdate(float dt)`
Query `Input::IsActionPressed(...)` and step `SpriteAnimation::Update(dt)` while moving (resetting to frame 0 when idle).

### Step 4: Z-Sort with `RenderQueue` & Draw Sprites/Text
`RenderQueue` lets you submit quads in any order (`z_index = 2.0f`, `0.0f`, `1.0f`, `1.5f`) and sorts them back-to-front on `Flush(view_proj)`. Then draw the animated sprite sheet frame using `hero_anim_.GetFrameUVs(&uv0, &uv1)` and HUD text with `font_->DrawString(...)`:

```cpp
render_queue_.Clear();
render_queue_.SubmitQuad({420.0f, 180.0f}, {180.0f, 180.0f}, color_mid, 2.0f);
render_queue_.SubmitQuad({0.0f, 0.0f}, {width, height}, color_bg, 0.0f);
render_queue_.Flush(view_proj);

engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
engine::math::Vector2 uv0, uv1;
hero_anim_.GetFrameUVs(&uv0, &uv1);
engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(player_pos_, {56.0f, 56.0f}, hero_tex_, uv0, uv1);
font_->DrawString("WASD / Arrows: Move", {16.0f, 18.0f}, engine::renderer::draw2d::Color::LightGray());
engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
```

---

## 3. Key Invariants & Pitfalls
* **Release shared GPU handles in `OnShutdown()`**: Reset `hero_tex_` and `font_` in `OnShutdown()` so GPU textures are released while the OpenGL context is still active.
* **No manual `Input::Update()` inside `Application`**: `Application::Run()` already calls `Input::Update()` each frame; calling it again breaks `IsActionJustPressed()` edge detection.
* **Always clear `RenderQueue`**: Call `render_queue_.Clear()` at the start of each frame (or check `Flush()` behavior) so commands don't accumulate across frames.

---

## 4. Suggested Exercises
1. Add a sprint key (`LeftShift`) bound to `"sprint"` that doubles `speed` and raises `hero_anim_.fps` to `14.0f`.
2. Add a second `RenderQueue::SubmitTexturedQuad` layer behind the player that scrolls at half speed for parallax depth.

**Next**: [Tutorial 02: ECS, Physics2D & Camera2D](02_ecs_physics_camera.md)
