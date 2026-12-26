# Core Subsystem

The **Core Subsystem** (`engine::core`, plus version helpers in `engine`) provides the `Application` lifecycle runner, centralized asset caching and path resolution (`AssetManager`), logging, assertions, frame timing (`Clock`/`Timestep`), tweening/easing (`Tween`/`easing`), scene state management (`SceneManager`), and publish/subscribe messaging (`EventBus`).

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/core/` (`assert.h`, `base.h`, `clock.h`, `easing.h`, `event_bus.h`, `log.h`, `scene.h`, `timestep.h`, `version.h`), plus Layer 3 `include/engine/app/application.h` and Layer 1 `include/engine/assets/asset_manager.h`
* **Internal Source**: `src/engine/core/`
* **Tests**: `tests/core_test.cpp`, `tests/scene_tween_test.cpp`, `tests/m11_test.cpp`

---

## 1. Modules

### A. Application Runner (`application.h`)
* **Header**: [application.h](../../include/engine/app/application.h)
* **Implementation**: [application.cpp](../../src/engine/app/application.cpp)
* **Namespace**: `engine::app`
* **Purpose**: Lightweight RAII runner handling `Log::Initialize()`, `Window::Create()`, optional `AudioEngine::Initialize()`, `PrimitiveRenderer::Initialize()`, `Clock`/`Input::Update()`, viewport clearing, and clean teardown.

```cpp
struct AppConfig {
  std::string title = "Agentic Game Engine";
  std::uint32_t width = 960;
  std::uint32_t height = 540;
  bool vsync = true;
  bool enable_audio = false;
  int max_frames = -1;  // -1 = run until closed
  engine::renderer::draw2d::Color clear_color{0.08f, 0.10f, 0.14f, 1.0f};
  float fixed_dt = 1.0f / 60.0f;      // <= 0 disables fixed-step updates
  float max_frame_dt = 0.25f;         // Clamp frame dt to prevent spiral-of-death
  int max_fixed_steps_per_frame = 8;  // Cap catch-up steps per frame
  bool auto_update_scene_manager = true;
};
```

| Method | Signature | Access / Role |
| :--- | :--- | :--- |
| Constructor | `explicit Application(AppConfig config)` | `public` — stores window/loop configuration. |
| `ParseMaxFrames` | `static int ParseMaxFrames(int argc, char** argv)` | `public` — parses `--frames N` for headless smoke runs (returns `-1` if omitted). |
| `Run` | `int Run()` | `public` — initializes systems, executes the frame loop (`OnFixedUpdate` accumulator + `OnUpdate` + `OnRender`), and runs shutdown teardown. |
| `OnInit` | `virtual void OnInit()` | `protected` — override to load assets and initialize game state. |
| `OnFixedUpdate` | `virtual void OnFixedUpdate(float fixed_dt)` | `protected` — override for deterministic fixed-timestep simulation steps. |
| `OnUpdate` | `virtual void OnUpdate(float dt)` | `protected` — override for per-frame variable-timestep logic (`dt` in seconds). |
| `OnRender` | `virtual void OnRender(float width, float height)` | `protected` — override to render into the cleared viewport. |
| `OnShutdown` | `virtual void OnShutdown()` | `protected` — override to release custom resources before `SceneManager::Shutdown()` and renderer/window teardown. |
| `EnableSceneManager` | `SceneManager& EnableSceneManager()` | `protected` — lazily creates an owned `SceneManager` attached to the frame loop. |
| `AttachSceneManager` | `void AttachSceneManager(SceneManager* manager)` | `protected` — attaches an external non-owning `SceneManager*`. |
| `GetSceneManager` | `SceneManager* GetSceneManager() const` | `protected` — returns the active `SceneManager*` (or `nullptr`). |
| `GetFixedInterpolationAlpha` | `float GetFixedInterpolationAlpha() const` | `protected` — returns `[0, 1]` remainder interpolation alpha for smooth rendering. |
| `GetWindow` | `engine::platform::Window* GetWindow() const` | `protected` — returns active platform window pointer. |
| `GetConfig` | `const AppConfig& GetConfig() const` | `protected` — returns immutable `AppConfig`. |

### B. Base Definitions & Platform Macros (`base.h`)
* **Header**: [base.h](../../include/engine/core/base.h)
* **Purpose**:
  * Cross-platform detection macros (`ENGINE_PLATFORM_LINUX`, `ENGINE_PLATFORM_WINDOWS`, `ENGINE_PLATFORM_MACOS`).
  * Debug break macro (`ENGINE_DEBUGBREAK()`) mapped to platform intrinsics (`raise(SIGTRAP)` on POSIX, `__debugbreak()` on MSVC).
  * Note: ECS entity identifiers (`engine::ecs::EntityId`, `engine::ecs::kNullEntity`) live in [entity.h](../../include/engine/ecs/entity.h) (see [ECS Subsystem](ecs.md)).

### C. Semantic Versioning (`version.h`)
* **Header**: [version.h](../../include/engine/core/version.h)
* **Implementation**: [version.cpp](../../src/engine/core/version.cpp)
* **API (`namespace engine`)**:
  ```cpp
  engine::Version GetVersion();        // Returns struct { major, minor, patch }
  std::string GetVersionString();      // Returns formatted string (e.g. "0.1.0")
  ```

### D. Logging System (`log.h`)
* **Header**: [log.h](../../include/engine/core/log.h)
* **Implementation**: [log.cpp](../../src/engine/core/log.cpp)
* **API & Macros**:
  ```cpp
  engine::core::Log::Initialize();
  engine::core::Log::SetLevel(engine::core::LogLevel::kWarn);

  ENGINE_LOG_TRACE("Detailed trace output");
  ENGINE_LOG_INFO("Informational message");
  ENGINE_LOG_WARN("Warning condition");
  ENGINE_LOG_ERROR("Recoverable error");
  ENGINE_LOG_FATAL("Fatal engine error");
  ```

### E. Assertion Macros (`assert.h`)
* **Header**: [assert.h](../../include/engine/core/assert.h)
* **Behavior**:
  * Active in debug builds (`!defined(NDEBUG)`).
  * Evaluates condition; on failure, prints diagnostic information to `std::cerr` (file, line, condition, message) and triggers `ENGINE_DEBUGBREAK()`.
  * Stripped to no-op in Release builds (`-DNDEBUG`).
* **Usage**:
  ```cpp
  ENGINE_ASSERT(ptr != nullptr, "Pointer must not be null during initialization!");
  ```

### F. Frame Timing & Fixed-Timestep Accumulator (`clock.h`, `timestep.h`)
* **Headers**: [clock.h](../../include/engine/core/clock.h), [timestep.h](../../include/engine/core/timestep.h)
* **API**:
  * `Timestep`: lightweight float wrapper with implicit `operator float()`, `GetSeconds()`, and `GetMilliseconds()`.
  * `Clock`: `Tick()` returns clamped non-negative frame delta `Timestep`, `ResetTick()` resets the tick baseline, and `GetTotalElapsedSeconds()` returns total seconds since creation.
  * `FixedTimestepAccumulator`: deterministic fixed-step accumulator (`fixed_dt = 1.0f / 60.0f`, `max_frame_dt = 0.25f`, `max_steps_per_frame = 8`) with `ClampFrameDt(raw_dt)`, `Advance(raw_dt, on_fixed_step, &out_clamped_dt)`, `GetAlpha()`, and `Reset()`. Discards excess accumulated debt if `max_steps_per_frame` is hit to prevent spiral-of-death.

### G. Scene Management & Tweening (`scene.h`, `easing.h`)
* **Headers**: [scene.h](../../include/engine/core/scene.h), [easing.h](../../include/engine/core/easing.h)
* **`Scene` / `SceneManager`**:
  * `Scene` hooks: `OnEnter()`, `OnExit()`, `OnFixedUpdate(Timestep fixed_dt)`, `OnUpdate(Timestep dt)`, `OnRender()`.
  * `SceneManager`: `RegisterScene(name, std::unique_ptr<Scene>)`, `SwitchTo(name)`, `FixedUpdate(Timestep fixed_dt)`, `Update(Timestep dt)`, `Render()`, `Shutdown()`, `HasScene(name)`, `GetCurrentSceneName()`, `GetCurrentScene()`.
  * Note: When `EnableSceneManager()` or `AttachSceneManager()` is used with `AppConfig::auto_update_scene_manager = true`, `Application::Run()` steps `FixedUpdate`, `Update`, `Render`, and calls `SceneManager::Shutdown()` before renderer/window teardown.
* **`easing` & `Tween<T>`**:
  * Normalized `[0, 1]` functions in `engine::core::easing`: `Linear`, `EaseInQuad`, `EaseOutQuad`, `EaseInOutQuad`, `EaseOutCubic`, `EaseInOutCubic`, `EaseOutBack`.
  * `Tween<T>(start, end, duration_seconds, ease_fn = easing::Linear)` with `Update(delta_seconds)`, `GetValue()`, `IsFinished()`, and `Reset()`.

### H. EventBus (`event_bus.h`)
* **Header**: [event_bus.h](../../include/engine/core/event_bus.h) (header-only)
* **Purpose**: Lightweight publish/subscribe message bus for decoupled C++ and Lua communication (`engine.emit` / `engine.on`).
* **When to Use `EventBus::Global()` vs. `Registry::Events()`**:
  * Use **`EventBus::Global()`** for cross-cutting, game-wide topics not owned by a single entity (e.g. `"level_loaded"`, `"score_changed"`, `"audio_muted"`).
  * Use **`Registry::Events()`** (`engine::ecs::EntityEvents` — see [ECS Subsystem](ecs.md) and [ADR 0007](../adr/0007-ecs-hierarchy-and-entity-events.md)) for targeted entity delivery (`EmitTo`), ancestor bubbling with consumption (`EmitUp`), and subtree broadcasts (`EmitDown`) with automatic cleanup on entity destruction.
* **API**:
  | Method | Signature | Description |
  | :--- | :--- | :--- |
  | `Global` | `static EventBus& Global()` | Returns the process-wide singleton `EventBus` instance. |
  | `Subscribe` | `ListenerId Subscribe(const std::string& event_name, Callback callback)` | Registers a listener (`std::function<void(const std::string& payload)>`) and returns a unique `ListenerId`. |
  | `Unsubscribe` | `void Unsubscribe(const std::string& event_name, ListenerId id)` | Removes a previously registered listener. |
  | `Emit` | `void Emit(const std::string& event_name, const std::string& payload = "")` | Dispatches `payload` to all current subscribers. Snapshots subscribers so callbacks can subscribe/unsubscribe safely. |
  | `Clear` | `void Clear()` | Removes all subscribers across all event names. |
  | `ListenerCount` | `std::size_t ListenerCount(const std::string& event_name) const` | Returns the active subscriber count for `event_name`. |

### I. AssetManager (`asset_manager.h`, `CORE-03`)
* **Header**: [asset_manager.h](../../include/engine/assets/asset_manager.h)
* **Implementation**: [asset_manager.cpp](../../src/engine/assets/asset_manager.cpp)
* **Namespace**: `engine::assets`
* **Purpose**: Centralized reference-counted cache for `Texture2D` and `Font` resources with configurable root path resolution, preventing duplicate disk reads and redundant GPU uploads.
* **API**:
  | Method | Signature | Description |
  | :--- | :--- | :--- |
  | `SetAssetRoot` | `static void SetAssetRoot(const std::string& root_path)` | Sets the base root directory used by `ResolvePath()`. |
  | `ResolvePath` | `static std::string ResolvePath(const std::string& relative_path)` | Checks `relative_path` as-is, then `asset_root / relative_path`, then `../../relative_path`, falling back to `relative_path`. |
  | `GetTexture` | `static std::shared_ptr<engine::renderer::hal::Texture2D> GetTexture(const std::string& path)` | Resolves `path` via `ResolvePath()` and returns a cached `Texture2D`, loading on cache miss. |
  | `GetTexture` (options) | `static std::shared_ptr<engine::renderer::hal::Texture2D> GetTexture(const std::string& path, const engine::renderer::hal::TextureSpecification& options)` | Loads/caches `Texture2D` with explicit `TextureFilter` / `TextureWrap` / `generate_mips`, keying non-default options separately. |
  | `RegisterTexture` | `static void RegisterTexture(const std::string& key, std::shared_ptr<engine::renderer::hal::Texture2D> texture)` | Registers an existing `Texture2D` under `key` (useful for procedural textures and tests). |
  | `GetFont` | `static std::shared_ptr<engine::renderer::draw2d::Font> GetFont(const std::string& path, int pixel_height)` | Resolves `path` via `ResolvePath()` and returns a cached `Font` keyed by `(path, pixel_height)`. |
  | `HasTexture` | `static bool HasTexture(const std::string& key)` | Returns `true` if a texture is cached under `key`. |
  | `HasFont` | `static bool HasFont(const std::string& path, int pixel_height)` | Returns `true` if a font is cached for `(path, pixel_height)`. |
  | `GetCachedTextureCount` | `static std::size_t GetCachedTextureCount()` | Returns the number of cached textures. |
  | `GetCachedFontCount` | `static std::size_t GetCachedFontCount()` | Returns the number of cached fonts. |
  | `GetCacheHits` | `static std::uint64_t GetCacheHits()` | Returns cumulative cache hit count. |
  | `GetCacheMisses` | `static std::uint64_t GetCacheMisses()` | Returns cumulative cache miss count. |
  | `Clear` | `static void Clear()` | Releases all cached `Texture2D`/`Font` handles and resets hit/miss counters. |

---

## 2. Usage Example (`Application` + `AssetManager` + `Tween`)

```cpp
#include <engine/engine.h>

class CoreSampleApp : public engine::app::Application {
 public:
  explicit CoreSampleApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)),
        x_tween_(80.0f, 760.0f, 1.5f, engine::core::easing::EaseOutBack) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot("assets");
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 22);
    auto& bus = engine::core::EventBus::Global();
    listener_id_ = bus.Subscribe("ping", [](const std::string& payload) {
      ENGINE_LOG_INFO("Ping received: " + payload);
    });
    bus.Emit("ping", "ready");
  }

  void OnUpdate(float dt) override {
    x_tween_.Update(dt);
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        x_tween_.GetValue(), 240.0f, 80.0f, 80.0f, engine::renderer::draw2d::Color::Cyan());
    if (font_) {
      font_->DrawString("Core Subsystem", {40.0f, height - 60.0f},
                        engine::renderer::draw2d::Color::White());
    }
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    engine::core::EventBus::Global().Unsubscribe("ping", listener_id_);
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::core::Tween<float> x_tween_;
  engine::core::EventBus::ListenerId listener_id_ = 0;
};

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Core Sample";
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);
  CoreSampleApp app(std::move(config));
  return app.Run();
}
```

---

## 3. Invariants & Rules

1. **Minimal Core Dependencies**: Foundational core primitives (`base.h`, `version.h`, `log.h`, `assert.h`, `event_bus.h`) depend only on the C++ Standard Library. `Application` and `AssetManager` coordinate higher subsystems cleanly behind `include/engine/`.
2. **Deterministic Startup & Shutdown**: `Application::Run()` calls `Log::Initialize()`, initializes `AudioEngine` (when `enable_audio == true`) and `PrimitiveRenderer`, runs `OnInit()` -> frame loop (`OnUpdate` / `OnRender`) -> `OnShutdown()`, and calls `PrimitiveRenderer::Shutdown()`, `AssetManager::Clear()`, and `AudioEngine::Shutdown()`. When writing a custom loop without `Application`, call `AssetManager::Clear()` before destroying the OpenGL context.

---

## 4. Demo Validation & Related ADRs

```bash
make tut-01
./build/demos/tut_01_hello_app --frames 10

make tut-02
./build/demos/tut_02_ecs_physics_camera --frames 10

make tech-ui-physics
./build/demos/tech_ui_camera_physics --frames 10
```

## v0.2.0 Layering & Additions

* **Pure Layer 0**: `core/` contains only foundation primitives (`assert.h`, `base.h`, `clock.h`, `easing.h`, `event_bus.h`, `log.h`, `scene.h`, `timer.h`, `timestep.h`, `version.h`).
* **Timers (`include/engine/core/timer.h`)**: `TimerManager`, `TimerHandle`, `After(delay, cb)`, `Every(interval, cb)`, `Cancel(handle)`, and `Update(dt)`.
* **Lifecycle Hardening**: `Log::Reset()` restores `LogLevel::kInfo` and clears any custom sink.
* **Relocated Facades (`0.2.x` forwarding headers retained)**:
  * `Application` / `AppConfig` / `ScaleMode` / `ViewportRect` → `include/engine/app/application.h` (`engine::app`, Layer 3).
  * `AssetManager` (plus `AssetManager::Shutdown()`) → `include/engine/assets/asset_manager.h` (`engine::assets`, Layer 1).

* **Related ADRs**: [ADR 0006 - Polling Input & Timestep](../adr/0006-polling-input-and-frame-timestep.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
