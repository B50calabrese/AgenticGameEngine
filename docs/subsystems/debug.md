# Debug Subsystem (`engine::debug`)

The **Debug** subsystem provides an in-engine command console (`DevConsole`) and a real-time frame/render telemetry overlay (`StatsOverlay`) rendered via `PrimitiveRenderer` and `Font`.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/debug/dev_console.h`, `include/engine/debug/stats_overlay.h`
* **Internal Source**: `src/engine/debug/dev_console.cpp`, `src/engine/debug/stats_overlay.cpp`
* **Tests**: `tests/debug_test.cpp`
* **Demos**: `demos/tutorials/02_ecs_physics_camera/main.cpp` (`make tut-02`)

---

## 1. Public API Surface

### A. Developer Console (`include/engine/debug/dev_console.h`)

`DevConsole` registers typed runtime command callbacks (`using CommandFn = std::function<std::string(const std::vector<std::string>&)>;`) with built-in `"help"` / command history output:

| Method | Signature | Description |
| :--- | :--- | :--- |
| `RegisterCommand` | `void RegisterCommand(const std::string& name, const std::string& description, CommandFn fn)` | Registers a named command handler and help description. |
| `Execute` | `bool Execute(const std::string& command_line)` | Parses and runs a whitespace-delimited command line, appending output to the console log. |
| `Toggle` / `SetOpen` / `IsOpen` | `void Toggle()`, `void SetOpen(bool open)`, `bool IsOpen() const` | Controls console visibility state. |
| `Update` | `void Update()` | Processes keyboard input when open. |
| `SetInputBuffer` / `GetInputBuffer` | `void SetInputBuffer(const std::string& text)`, `const std::string& GetInputBuffer() const` | Reads or sets the interactive command input buffer. |
| `GetOutputLog` / `ClearLog` | `const std::vector<std::string>& GetOutputLog() const`, `void ClearLog()` | Inspects or clears logged command output lines. |
| `Render` | `void Render(float viewport_width, float viewport_height, const std::shared_ptr<engine::renderer::draw2d::Font>& font) const` | Draws the console panel and log inside an active `PrimitiveRenderer::BeginBatch` frame. |

### B. Frame & Render Stats Overlay (`include/engine/debug/stats_overlay.h`)

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Update` | `void Update(float dt_seconds)` | Updates smoothed FPS and millisecond frame time. |
| `Toggle` / `SetVisible` / `IsVisible` | `void Toggle()`, `void SetVisible(bool visible)`, `bool IsVisible() const` | Controls overlay visibility (`true` by default). |
| `GetFps` / `GetFrameTimeMs` | `float GetFps() const`, `float GetFrameTimeMs() const` | Returns current computed FPS and frame time (ms). |
| `Render` | `void Render(float viewport_width, float viewport_height, const std::shared_ptr<engine::renderer::draw2d::Font>& font) const` | Renders FPS, frame time, draw calls, quad counts, and line counts inside an active batch. |

---

## 2. Usage Example (`Application` Integration)

```cpp
#include <engine/engine.h>
#include <engine/renderer/draw2d/font.h>

class DebugOverlayApp : public engine::app::Application {
 public:
  explicit DebugOverlayApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    console_.SetOpen(true);
    console_.RegisterCommand("reset_score", "Resets demo counter",
                             [this](const std::vector<std::string>&) {
                               score_ = 0;
                               return "Score reset to 0";
                             });
    console_.Execute("help");
  }

  void OnUpdate(float dt) override {
    stats_.Update(dt);
    console_.Update();
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
    console_.Render(width, height, font_);
    stats_.Render(width, height, font_);
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;
  int score_ = 0;
};
```

---

## 3. Demo Validation & Related ADRs

```bash
make tut-02
./build/demos/tut_02_ecs_physics_camera --frames 10
```

## World-Space Debug Draw (`include/engine/debug/debug_draw_2d.h`)

* **`DebugDraw2D` (`engine::debug`)**: Toggleable zero-allocation-after-warmup overlay built on `engine::renderer::draw2d::PrimitiveRenderer`.
* Primitives: `DrawLine`, `DrawBox`, `DrawCircle`, `DrawRayHit`.
* ECS helpers (const-safe via `Registry::GetView() const`, zero `const_cast`): `DrawColliders(registry)`, `DrawTilemapColliders(registry)`, `DrawCameraBounds(cam)`.
* Flush modes: `Flush(view_projection)` or `FlushInActiveBatch()`.

* **Related ADR**: [ADR 0012 - Immediate-Mode UI & Debug Overlay](../adr/0012-immediate-mode-ui-and-debug-overlay.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
