# Audio & Serialization Subsystems

The **Audio** (`engine::audio`) and **Serialization** (`engine::serialization`) subsystems provide platform-independent sound playback, key-value save states, game project manifests (`project.age`), and ECS scene serialization (`.scene`).

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/audio/audio_engine.h`, `include/engine/serialization/save_state.h`, `include/engine/serialization/project_manifest.h`, `include/engine/ecs/scene_serializer.h`
* **Internal Source**: `src/engine/audio/audio_engine.cpp`, `src/engine/serialization/save_state.cpp`, `src/engine/serialization/project_manifest.cpp`, `src/engine/ecs/scene_serializer.cpp`, `src/engine/ecs/scene_serializer_read.cpp`
* **Tests**: `tests/audio_serialization_test.cpp`

---

## 1. Audio (`engine::audio::AudioEngine`)

Defined in `include/engine/audio/audio_engine.h`, `AudioEngine` is a cross-platform real-time audio mixer backed by **`miniaudio` (`v0.11.21`)** (`AUD-02`). `miniaudio.h` is strictly private to `src/engine/audio/audio_engine.cpp` so zero third-party audio headers leak into downstream consumers.

### Public API (`include/engine/audio/audio_engine.h`)
Uses opaque `SoundHandle` identifiers (`handle.IsValid()` checks `id != 0`):

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Initialize` / `Shutdown` / `IsInitialized` | `bool Initialize()`, `void Shutdown()`, `bool IsInitialized()` | Initializes or tears down the `miniaudio` engine and device (handled automatically by `engine::app::Application` when `AppConfig::enable_audio = true`). |
| `LoadSound` | `SoundHandle LoadSound(const std::string& path)` | Resolves `path` (or generates a synthetic WAV fallback on miss), pre-decodes the asset into memory once (`MA_SOUND_FLAG_DECODE`), and pre-allocates a pooled `ma_sound` ring so `PlaySfx()` performs zero file I/O. |
| `PlaySfx` | `void PlaySfx(SoundHandle handle, float volume = 1.0f, float pitch = 1.0f)` | Reuses/restarts a pooled `ma_sound` voice from `handle` (restarting the oldest voice when saturated), clamping `volume` to `[0.0f, 2.0f]` and `pitch` to `[0.25f, 4.0f]`. |
| `PlayMusic` | `bool PlayMusic(const std::string& path, bool loop = true, float volume = 1.0f)` | Streams background music with optional looping and initial volume. |
| `StopMusic` / `IsMusicPlaying` | `void StopMusic()`, `bool IsMusicPlaying()` | Stops or queries active background music playback. |
| `SetMusicVolume` | `void SetMusicVolume(float volume)` | Adjusts background music volume live without restarting playback. |
| `SetMasterVolume` / `GetMasterVolume` | `void SetMasterVolume(float volume)`, `float GetMasterVolume()` | Sets or queries the global mixer master volume. |
| `GetActiveVoiceCount` | `std::size_t GetActiveVoiceCount()` | Returns the number of currently active SFX/music mixer voices. |
| `IsUsingNullBackend` | `bool IsUsingNullBackend()` | Returns `true` when running on the automatic `ma_backend_null` fallback. |

### Usage Example (`AudioEngine`)

```cpp
// In an Application subclass with config.enable_audio = true:
auto click_sfx = engine::audio::AudioEngine::LoadSound("sfx/click.wav");
engine::audio::AudioEngine::SetMasterVolume(0.75f);
engine::audio::AudioEngine::PlaySfx(click_sfx, 0.9f, 1.05f);
engine::audio::AudioEngine::PlayMusic("music/ambient.ogg", /*loop=*/true, /*volume=*/0.5f);
```

### Headless CI Fallback (`ma_backend_null`)
When no hardware audio device is available (such as headless Linux CI containers), `AudioEngine::Initialize()` automatically falls back to `miniaudio`'s `ma_backend_null` device (`IsUsingNullBackend() == true`). All sound loading, voice tracking, volume/pitch calls, and tests execute deterministically without error.

* **Related ADR**: [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md)

---

## 2. Save State Serialization (`engine::serialization::SaveState`)

Defined in `include/engine/serialization/save_state.h`, `SaveState` is a lightweight key-value container backed by `std::unordered_map<std::string, std::string>` for persisting game progress, settings, and metadata:

- **Typed Writers**: `SetInt`, `SetUint32`, `SetFloat`, `SetBool`, `SetString` (`SetString` sanitizes `\r`/`\n` to spaces)
- **Typed Readers**: `GetInt`, `GetUint32`, `GetFloat`, `GetBool`, `GetString` (all accept fallback default values)
- **Inspection & Reset**: `HasKey(const std::string& key) const`, `Clear()`
- **String & File I/O**: `SerializeToString()`, `DeserializeFromString(const std::string& data)`, `SaveToFile(const std::string& path) const`, `LoadFromFile(const std::string& path)`

```cpp
#include "engine/serialization/save_state.h"
#include <filesystem>

const std::string save_path =
    (std::filesystem::temp_directory_path() / "player_progress.sav").string();

engine::serialization::SaveState save;
save.SetInt("gold", 250);
save.SetBool("boss_defeated", true);
save.SaveToFile(save_path);

engine::serialization::SaveState loaded;
if (loaded.LoadFromFile(save_path)) {
  const int gold = loaded.GetInt("gold", 0);
  const bool defeated = loaded.GetBool("boss_defeated", false);
  (void)gold;
  (void)defeated;
}
```

---

## 3. Project Manifest (`engine::serialization::ProjectManifest`)

Defined in `include/engine/serialization/project_manifest.h`, `ProjectManifest` represents a game project descriptor file (typically `project.age`) used by the Editor and `age_runtime` loaders to track a project's metadata and ordered scene list.

```cpp
namespace engine::serialization {

struct ProjectManifest {
  std::string name = "Untitled Game";
  std::string start_scene;
  std::vector<std::string> scenes;

  bool SaveToFile(const std::string& path) const;
  bool LoadFromFile(const std::string& path);
};

}  // namespace engine::serialization
```

| Member | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `name` | `std::string` | `"Untitled Game"` | Display name of the game project. |
| `start_scene` | `std::string` | `""` | Path or identifier of the initial scene loaded on startup. |
| `scenes` | `std::vector<std::string>` | `{}` | Ordered list of scene paths belonging to the project. |
| `SaveToFile` | `bool (const std::string& path) const` | — | Serializes `name`, `start_scene`, `scene_count`, and indexed `scene_0`..`scene_N` keys via `SaveState::SaveToFile`. |
| `LoadFromFile` | `bool (const std::string& path)` | — | Loads and parses a manifest file via `SaveState::LoadFromFile`, repopulating `name`, `start_scene`, and `scenes`. |

---

## 4. ECS Scene Serialization (`engine::ecs::SceneSerializer`)

Defined in `include/engine/ecs/scene_serializer.h`, `SceneSerializer` persists all tagged entities (`TagComponent`) and their attached gameplay components inside an `engine::ecs::Registry` to and from `.scene` files.

### Public API
| Method | Signature | Description |
| :--- | :--- | :--- |
| `Save` | `static bool Save(const std::string& path, engine::ecs::Registry& registry)` | Saves entities (`TagComponent`, `TilemapComponent`, `HierarchyComponent`, `Camera2DComponent`) in deterministic hierarchy root-to-child sibling order (`Hierarchy::VisitSubtree`), excluding auto-generated `TilemapComponent::baked_collider_entities` and remapping parent/camera-target indices. |
| `Load` | `static bool Load(const std::string& path, engine::ecs::Registry& registry, engine::ecs::EntityId* out_first_entity = nullptr)` | Loads `.scene` entities into `registry`, restores hierarchy links via `Hierarchy::SetParent` + `TransformHierarchySystem::Update`, remaps `Camera2DComponent::target`, marks loaded tilemaps `colliders_dirty = true` (deferred until the caller invokes `TilemapSystem::SyncAllDirtyColliders(registry)`), and optionally writes the first loaded `EntityId` to `out_first_entity`. |

### Serialized Components
`SceneSerializer` persists the following component set on each saved entity (with backward-compatible defaults when loading legacy `.scene` files):
- `TagComponent`
- `HierarchyComponent` (remapped parent-child links & sibling order)
- `Transform2DComponent` (`position`, `scale`, `rotation_radians`)
- `SpriteComponent` (`size`, `color`, `texture` via `AssetManager::GetTexture`, `flip_x`/`flip_y`, `pivot`, `current_clip`, `animation`, and full `clips` map including `SpriteFrame` UVs/durations/events)
- `ScriptComponent` (`script_path`)
- `AudioSourceComponent` (`sound_path`, `volume`, `loop`, `play_on_start`)
- `RigidBody2DComponent` (`velocity`, `gravity_scale`, `drag`, `is_kinematic`)
- `BoxCollider2DComponent` (`size`, `offset`, `is_trigger`, `layer`, `mask`)
- `HealthComponent` (`hp`, `max_hp`)
- `Camera2DComponent` (`position`, `zoom`, viewport size, remapped `target`, smoothing, deadzone, bounds, trauma decay/max offset)
- `TilemapComponent` (`offset`, `visible`, `collider_layer`/`mask`, `tile_size`, atlas dims/texture, `solid_tiles`, `tile_flags`, `tile_colors`, base `tiles`, and ordered `layers`)

### Usage Example (`SceneSerializer`)

```cpp
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/ecs/scene_serializer.h"
#include <filesystem>

const std::string scene_path =
    (std::filesystem::temp_directory_path() / "level1.scene").string();

engine::ecs::Registry src;
auto hero = src.CreateEntity();
src.AddComponent<engine::ecs::TagComponent>(hero, "Hero");
src.AddComponent<engine::ecs::Transform2DComponent>(hero, engine::math::Vector2{120.0f, 80.0f});
src.AddComponent<engine::ecs::HealthComponent>(hero, 100.0f, 100.0f);
engine::ecs::SceneSerializer::Save(scene_path, src);

engine::ecs::Registry dst;
engine::ecs::EntityId first = engine::ecs::kNullEntity;
if (engine::ecs::SceneSerializer::Load(scene_path, dst, &first)) {
  // `dst` contains restored Hero entity and components
}
```

---

## 5. Demo Validation & Related ADRs

```bash
make tech-visuals
./build/demos/tech_visuals_audio --frames 10

make game-adventure
./build/demos/game_action_adventure --frames 10

./build/tools/age_runtime --scene demos/editor_samples/level1.scene --frames 10
```

## v0.2.0 Spatial Audio & Layer Separation

* **Audio Buses & Spatial Panning**: `AudioEngine` exposes `PlaySfxAt(handle, x, y, volume)`, `SetSfxVolume(vol)`, `SetMusicVolume(vol)`, and `SetListenerPosition(x, y)`.
* **Serialization Layer Split**:
  * Standalone Layer 1 (`include/engine/serialization/`): `SaveState` (`save_state.h`) and `ProjectManifest` (`project_manifest.h`) have zero ECS dependencies.
  * ECS-Aware Layer 2 (`include/engine/ecs/scene_serializer.h`): `SceneSerializer` lives in `engine::ecs` (deprecated forwarding header retained at `include/engine/serialization/scene_serializer.h` for `0.2.x`).

* **Related ADRs**: [ADR 0011 - Scene, Project & Save Serialization](../adr/0011-scene-project-and-save-serialization.md), [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md), [ADR 0019 - Repo-Wide Package Layering, Versioning & Agent Governance](../adr/0019-repo-wide-package-layering-versioning-and-governance.md)
