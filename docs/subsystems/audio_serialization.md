# Audio & Serialization Subsystems

The **Audio** (`engine::audio`) and **Serialization** (`engine::serialization`) subsystems provide platform-independent sound playback, key-value save states, and game project manifests (`project.age`).

* **Status**: Active & Implemented
* **Public Headers**: `include/engine/audio/audio_engine.h`, `include/engine/serialization/save_state.h`, `include/engine/serialization/project_manifest.h`
* **Internal Source**: `src/engine/audio/audio_engine.cpp`, `src/engine/serialization/save_state.cpp`, `src/engine/serialization/project_manifest.cpp`
* **Tests**: `tests/audio_serialization_test.cpp`

---

## 1. Audio (`engine::audio::AudioEngine`)

Defined in `include/engine/audio/audio_engine.h`, `AudioEngine` provides a static facade for SFX and background music playback using opaque `SoundHandle` identifiers (`id != 0` indicates a valid handle):

- `static bool Initialize()` / `static void Shutdown()` / `static bool IsInitialized()`
- `static SoundHandle LoadSound(const std::string& path)`
- `static void PlaySfx(SoundHandle handle, float volume = 1.0f)`
- `static bool PlayMusic(const std::string& path, bool loop = true, float volume = 1.0f)`
- `static void StopMusic()` / `static bool IsMusicPlaying()`
- `static void SetMasterVolume(float volume)` / `static float GetMasterVolume()`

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
```
