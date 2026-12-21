# Submodule Consumer Integration Guide

This guide details how to integrate the **Agentic Game Engine** into downstream GitHub game projects as a git submodule.

---

## 1. Adding the Submodule

In your game's repository, run:

```bash
git submodule add https://github.com/B50calabrese/AgenticGameEngine.git third_party/engine
git submodule update --init --recursive
```

This clones the engine into `third_party/engine` without checking in raw duplicate files.

---

## 2. CMake Integration

The engine is engineered specifically for clean `add_subdirectory()` consumption. When consumed as a submodule:
* Engine unit tests (`ENGINE_BUILD_TESTS`), demos (`ENGINE_BUILD_DEMOS`), and tools (`ENGINE_BUILD_TOOLS`) are **automatically disabled** (you can opt into tools independently with `-DENGINE_BUILD_TOOLS=ON` without building demos).
* Only the clean public API in `include/` is exposed to your project. Internal headers in `src/` remain private (never leaking GLFW, OpenGL/GLAD, `miniaudio`, Lua, or Dear ImGui headers).

### Sample `CMakeLists.txt` for Your Game:
```cmake
cmake_minimum_required(VERSION 3.16)
project(SuperSpaceShooter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 1. Embed Engine
add_subdirectory(third_party/engine)

# 2. Define Game Executable
add_executable(SuperSpaceShooter
    src/main.cpp
    src/player.cpp
)

# 3. Link against engine::engine alias
target_link_libraries(SuperSpaceShooter
    PRIVATE
        engine::engine
)
```

---

## 3. Minimal Game Loop Example (`engine::app::Application`)

Subclass `engine::app::Application` for automatic window creation, OpenGL context setup, input edge-tracking (`Input::Update()`), frame delta timing, and deterministic teardown:

```cpp
#include <engine/engine.h>

class ShooterApp : public engine::app::Application {
 public:
  explicit ShooterApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot("assets");
    ENGINE_LOG_INFO("SuperSpaceShooter started on Engine " + engine::GetVersionString());
  }

  void OnUpdate(float dt) override {
    if (engine::input::Input::IsMouseButtonPressed(engine::input::MouseButton::Left)) {
      const auto cursor = engine::input::Input::GetMousePositionBottomLeft(
          static_cast<float>(GetConfig().height));
      player_pos_ = cursor;
    } else {
      player_pos_.x += 80.0f * dt;
    }
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        player_pos_, {48.0f, 48.0f}, engine::renderer::draw2d::Color::Cyan());
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

 private:
  engine::math::Vector2 player_pos_{120.0f, 240.0f};
};

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "SuperSpaceShooter";
  config.width = 960;
  config.height = 540;
  config.enable_audio = true;  // Initializes AudioEngine automatically
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  ShooterApp app(std::move(config));
  return app.Run();
}
```

---

## 4. Best Practices for Submodule Consumers

1. **Include Pattern**:
   Always include public headers using the namespaced prefix:
   ```cpp
   #include <engine/engine.h>
   #include <engine/app/application.h>
   #include <engine/assets/asset_manager.h>
   ```
2. **Configure Asset Root Once**:
   Call `engine::assets::AssetManager::SetAssetRoot("assets")` in `OnInit()`. `AssetManager::GetTexture()`, `AssetManager::GetFont()`, and `AssetManager::ResolvePath()` will resolve relative paths cleanly across working directories without custom path-resolution helpers.
3. **Bottom-Left Screen & UI Coordinates**:
   `PrimitiveRenderer`, `UIContext`, and `Camera2DSystem::ScreenToWorld` all share a bottom-left origin `(0, 0)`. Always call `engine::input::Input::GetMousePositionBottomLeft(viewport_height)` instead of manually flipping `Y`.
4. **ECS Entities & Scene Persistence**:
   - Use `engine::ecs::kNullEntity` (`engine::ecs::EntityId`) for null entity handles.
   - Use `engine::ecs::SceneSerializer::Save()` and `SceneSerializer::Load()` for `.scene` persistence, and `std::filesystem::temp_directory_path()` for temporary test files.
5. **Never Touch Engine Internals**:
   Do not include headers from `src/engine/`. If you need functionality not yet exposed, submit an issue or feature request to add a clean public interface under `include/engine/`.
6. **Updating the Engine**:
   To pull the latest engine updates into your game:
   ```bash
   cd third_party/engine
   git pull origin main
   cd ../..
   git add third_party/engine
   git commit -m "chore: bump engine submodule to latest"
   ```
