# Audio & Serialization Subsystems

The **Audio** (`engine::audio`) and **Serialization** (`engine::serialization`) subsystems provide platform-independent sound playback, key-value save states, and game project manifests (`project.age`).

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/audio/audio_engine.h`, `include/engine/serialization/save_state.h`, `include/engine/serialization/project_manifest.h`
* **Internal Source**: `src/engine/audio/audio_engine.cpp`, `src/engine/serialization/save_state.cpp`, `src/engine/serialization/project_manifest.cpp`
* **Tests**: `tests/audio_serialization_test.cpp`

---

## 1. Audio (`engine::audio::AudioEngine`)

Defined in `include/engine/audio/audio_engine.h`, `AudioEngine` is a cross-platform real-time audio mixer backed by **`miniaudio` (`v0.11.21`)** (`AUD-02`). `miniaudio.h` is strictly private to `src/engine/audio/audio_engine.cpp` so zero third-party audio headers leak into downstream consumers.

### Public API (`include/engine/audio/audio_engine.h`)
Uses opaque `SoundHandle` identifiers (`id != 0` indicates a valid handle):

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Initialize` / `Shutdown` / `IsInitialized` | `bool Initialize()`, `void Shutdown()`, `bool IsInitialized()` | Initializes or tears down the `miniaudio` engine and device. |
| `LoadSound` | `SoundHandle LoadSound(const std::string& path)` | Loads/registers an audio asset path and returns a `SoundHandle`. |
| `PlaySfx` | `void PlaySfx(SoundHandle handle, float volume = 1.0f, float pitch = 1.0f)` | Plays a polyphonic sound effect voice with per-play `volume` and `pitch` multiplier. |
| `PlayMusic` | `bool PlayMusic(const std::string& path, bool loop = true, float volume = 1.0f)` | Streams background music with optional looping and initial volume. |
| `StopMusic` / `IsMusicPlaying` | `void StopMusic()`, `bool IsMusicPlaying()` | Stops or queries active background music playback. |
| `SetMusicVolume` | `void SetMusicVolume(float volume)` | Adjusts background music volume live without restarting playback. |
| `SetMasterVolume` / `GetMasterVolume` | `void SetMasterVolume(float volume)`, `float GetMasterVolume()` | Sets or queries the global mixer master volume. |
| `GetActiveVoiceCount` | `std::size_t GetActiveVoiceCount()` | Returns the number of currently active SFX/music mixer voices. |
| `IsUsingNullBackend` | `bool IsUsingNullBackend()` | Returns `true` when running on the automatic `ma_backend_null` fallback. |

### Headless CI Fallback (`ma_backend_null`)
When no hardware audio device is available (such as headless Linux CI containers), `AudioEngine::Initialize()` automatically falls back to `miniaudio`'s `ma_backend_null` device (`IsUsingNullBackend() == true`). All sound loading, voice tracking, volume/pitch calls, and tests execute deterministically without error.

* **Related ADR**: [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md)

---

## 2. Save State Serialization (`engine::serialization::SaveState`)

Defined in `include/engine/serialization/save_state.h`, `SaveState` is a lightweight key-value container backed by `std::unordered_map<std::string, std::string>` for persisting game progress, settings, and scene metadata:

- **Typed Writers**: `SetInt`, `SetFloat`, `SetBool`, `SetString`
- **Typed Readers**: `GetInt`, `GetFloat`, `GetBool`, `GetString` (all accept fallback default values)
- **Inspection & Reset**: `HasKey(const std::string& key) const`, `Clear()`
- **String & File I/O**: `SerializeToString()`, `DeserializeFromString(const std::string& data)`, `SaveToFile(const std::string& path) const`, `LoadFromFile(const std::string& path)`

---

## 3. Project Manifest (`engine::serialization::ProjectManifest`)

Defined in `include/engine/serialization/project_manifest.h`, `ProjectManifest` represents a game project descriptor file (typically `project.age`) used by the Editor and runtime loaders to track a project's metadata and ordered scene list.

### Public Struct & Methods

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
| `LoadFromFile` | `bool (const std::string& path)` | — | Loads and parses a manifest file via `SaveState::LoadFromFile`, repopulating `name`, `start_scene`, and `scenes`. Returns `false` if the file cannot be read. |

### Usage Example

```cpp
#include "engine/serialization/project_manifest.h"

engine::serialization::ProjectManifest manifest;
manifest.name = "Dungeon Quest";
manifest.start_scene = "scenes/title.scene";
manifest.scenes = {"scenes/title.scene", "scenes/level1.scene"};
manifest.SaveToFile("project.age");

engine::serialization::ProjectManifest loaded;
if (loaded.LoadFromFile("project.age")) {
  // loaded.name == "Dungeon Quest"
  // loaded.start_scene == "scenes/title.scene"
  // loaded.scenes.size() == 2
}
```

---

## 4. Demo Validation

```bash
make audio-demo
./build/demos/audio_demo --frames 10

make save-demo
./build/demos/save_demo --frames 10

make m12-demo
./build/demos/m12_demo --frames 10
```
