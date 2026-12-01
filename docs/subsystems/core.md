# Core Subsystem

The **Core Subsystem** provides foundational utilities, logging, version metadata, platform detection, assertion macros, decoupled publish/subscribe messaging (`EventBus`), and centralized asset caching (`AssetManager`) utilized across all engine modules.

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/core/`
* **Internal Source**: `src/engine/core/`
* **Tests**: `tests/core_test.cpp`

---

## 1. Modules

### A. Base Definitions (`base.h`)
* **Header**: [include/engine/core/base.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/base.h)
* **Purpose**:
  * Cross-platform detection macros (`ENGINE_PLATFORM_LINUX`, `ENGINE_PLATFORM_WINDOWS`, `ENGINE_PLATFORM_MACOS`).
  * Debug break macro (`ENGINE_DEBUGBREAK()`) mapped to platform intrinsics (`raise(SIGTRAP)` on POSIX, `__debugbreak()` on MSVC).
  * Fundamental aliases (`EntityID`, `kNullEntity`).

### B. Semantic Versioning (`version.h`)
* **Header**: [include/engine/core/version.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/version.h)
* **Implementation**: [src/engine/core/version.cpp](file:///home/antonio/code/AgenticGameEngine/src/engine/core/version.cpp)
* **API**:
  ```cpp
  engine::Version GetVersion();        // Returns struct { major, minor, patch }
  std::string GetVersionString();      // Returns formatted string (e.g. "0.1.0")
  ```

### C. Logging System (`log.h`)
* **Header**: [include/engine/core/log.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/log.h)
* **Implementation**: [src/engine/core/log.cpp](file:///home/antonio/code/AgenticGameEngine/src/engine/core/log.cpp)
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

### D. Assertion Macros (`assert.h`)
* **Header**: [include/engine/core/assert.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/assert.h)
* **Behavior**:
  * Active in debug builds (`!defined(NDEBUG)`).
  * Evaluates condition; on failure, prints diagnostic information to `std::cerr` (file, line, condition, message) and triggers `ENGINE_DEBUGBREAK()`.
  * Stripped to no-op in Release builds (`-DNDEBUG`).
* **Usage**:
  ```cpp
  ENGINE_ASSERT(ptr != nullptr, "Pointer must not be null during initialization!");
  ```

### E. EventBus (`event_bus.h`)
* **Header**: [include/engine/core/event_bus.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/event_bus.h) (header-only)
* **Purpose**: Lightweight publish/subscribe message bus for decoupled C++ and Lua communication (`engine.emit` / `engine.on`).
* **When to Use `EventBus::Global()` vs. `Registry::Events()`**:
  * Use **`EventBus::Global()`** for cross-cutting, game-wide topics not owned by a single entity (e.g. `"level_loaded"`, `"score_changed"`, `"audio_muted"`).
  * Use **`Registry::Events()`** (`engine::ecs::EntityEvents` — see [ECS Subsystem](ecs.md) and [ADR 0007](../adr/0007-ecs-hierarchy-and-entity-events.md)) for targeted entity delivery (`EmitTo`), ancestor bubbling with consumption (`EmitUp`), and subtree broadcasts (`EmitDown`) with automatic cleanup on entity destruction.
* **Types**:
  * `EventBus::Callback` — `std::function<void(const std::string& payload)>`
  * `EventBus::ListenerId` — `std::uint64_t`
* **API**:
  | Method | Signature | Description |
  | :--- | :--- | :--- |
  | `Global` | `static EventBus& Global()` | Returns the process-wide singleton `EventBus` instance. |
  | `Subscribe` | `ListenerId Subscribe(const std::string& event_name, Callback callback)` | Registers a listener for `event_name` and returns a unique `ListenerId`. |
  | `Unsubscribe` | `void Unsubscribe(const std::string& event_name, ListenerId id)` | Removes a previously registered listener. |
  | `Emit` | `void Emit(const std::string& event_name, const std::string& payload = "")` | Dispatches `payload` to all current subscribers. Snapshots the subscriber vector before dispatch so callbacks can safely subscribe/unsubscribe during emission. |
  | `Clear` | `void Clear()` | Removes all subscribers across all event names. |
  | `ListenerCount` | `std::size_t ListenerCount(const std::string& event_name) const` | Returns the active subscriber count for `event_name`. |
* **Usage**:
  ```cpp
  auto& bus = engine::core::EventBus::Global();
  auto id = bus.Subscribe("score_changed", [](const std::string& payload) {
    ENGINE_LOG_INFO("New score: " + payload);
  });
  bus.Emit("score_changed", "100");
  bus.Unsubscribe("score_changed", id);
  ```

### F. AssetManager (`asset_manager.h`, `CORE-03`)
* **Header**: [include/engine/core/asset_manager.h](file:///home/antonio/code/AgenticGameEngine/include/engine/core/asset_manager.h)
* **Implementation**: [src/engine/core/asset_manager.cpp](file:///home/antonio/code/AgenticGameEngine/src/engine/core/asset_manager.cpp)
* **Purpose**: Centralized reference-counted cache for `Texture2D` and `Font` resources, preventing duplicate disk reads and redundant GPU uploads across entities and systems.
* **API**:
  | Method | Signature | Description |
  | :--- | :--- | :--- |
  | `GetTexture` | `static std::shared_ptr<engine::renderer::Texture2D> GetTexture(const std::string& path)` | Returns a cached `Texture2D` for `path`, loading from disk on cache miss. |
  | `RegisterTexture` | `static void RegisterTexture(const std::string& key, std::shared_ptr<engine::renderer::Texture2D> texture)` | Registers an existing `Texture2D` under `key` (useful for procedural textures and tests). |
  | `GetFont` | `static std::shared_ptr<engine::renderer::Font> GetFont(const std::string& path, int pixel_height)` | Returns a cached `Font` keyed by `(path, pixel_height)`, loading on cache miss. |
  | `HasTexture` | `static bool HasTexture(const std::string& key)` | Returns `true` if a texture is cached under `key`. |
  | `HasFont` | `static bool HasFont(const std::string& path, int pixel_height)` | Returns `true` if a font is cached for `(path, pixel_height)`. |
  | `GetCachedTextureCount` | `static std::size_t GetCachedTextureCount()` | Returns the number of cached textures. |
  | `GetCachedFontCount` | `static std::size_t GetCachedFontCount()` | Returns the number of cached fonts. |
  | `GetCacheHits` | `static std::uint64_t GetCacheHits()` | Returns cumulative cache hit count. |
  | `GetCacheMisses` | `static std::uint64_t GetCacheMisses()` | Returns cumulative cache miss count. |
  | `Clear` | `static void Clear()` | Releases all cached `Texture2D`/`Font` handles and resets hit/miss counters. |
* **Usage**:
  ```cpp
  auto font = engine::core::AssetManager::GetFont("assets/fonts/Quicksand-Regular.ttf", 18);
  auto same_font = engine::core::AssetManager::GetFont("assets/fonts/Quicksand-Regular.ttf", 18);
  // GetCacheMisses() == 1, GetCacheHits() == 1
  ```

---

## 2. Invariants & Rules

1. **Minimal Core Dependencies**: Foundational core primitives (`base.h`, `version.h`, `log.h`, `assert.h`, `event_bus.h`) depend only on the C++ Standard Library. `AssetManager` bridges core caching with `engine::renderer::Texture2D` and `Font`.
2. **Deterministic Startup & Shutdown**: `engine::core::Log::Initialize()` must be invoked before any subsystem logs messages. Call `engine::core::AssetManager::Clear()` before destroying the OpenGL context so cached GPU textures and font atlases are released cleanly.

---

## 3. Demo Validation

Run the Milestone 11 demo (`demos/m11_demo/main.cpp`) demonstrating `EventBus` messaging and `AssetManager` cache hit/miss tracking:
```bash
make m11-demo
./build/demos/m11_demo --frames 10
```
