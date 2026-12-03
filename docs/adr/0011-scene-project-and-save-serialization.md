# ADR 0011: Line-Oriented Key-Value Serialization for Save States, Projects & Scenes

* **Status**: Accepted
* **Date**: 2026-12-02
* **Author(s)**: Systems Agent
* **Deciders**: Orchestrator, Systems Agent, User

## Context and Problem Statement

**AgenticGameEngine** needs a portable persistence layer serving three use cases across standalone runtimes (`age_runtime`), Lua gameplay scripts, and the 2D Dear ImGui editor:
1. **Gameplay Save States**: Persisting run progress, high scores, and user settings (`SaveState`, plus Lua `engine.save_int` / `engine.load_int`).
2. **Project Manifests (`project.age`)**: Describing a game's title, startup scene, and ordered scene list (`ProjectManifest`).
3. **Scene & Prefab Files (`.scene`, `.prefab`)**: Saving and loading ECS entity lists and component properties in human-readable, Git-diffable text files.

Adding a third-party JSON, YAML, or binary schema library to `include/engine/serialization/` would either leak external types into consumer headers or add build complexity for simple flat/indexed metadata.

## Considered Options

* **Option 1: Third-Party JSON / YAML Library (e.g., `nlohmann/json`, `yaml-cpp`)**
  * *Pros*: Native nested objects/arrays and widespread tooling support.
  * *Cons*: Heavy template headers or extra `FetchContent` dependency; temptation to expose JSON types in `include/engine/serialization/`.
* **Option 2: Custom Binary Serialization Format**
  * *Pros*: Compact files and fast raw reads/writes.
  * *Cons*: Opaque in `git diff`, fragile across component field additions without versioned schema migrations, and harder to inspect or author in tests/demos.
* **Option 3: Zero-Dependency Line-Oriented `key=value` `SaveState` + `ProjectManifest` Layer**
  * *Pros*: Pure C++17 standard library (`<string>`, `<unordered_map>`, `<fstream>`, `<sstream>`); human-readable and Git-friendly; resilient fallback defaults when new component keys are introduced; zero third-party header leakage.
  * *Cons*: Flat namespace requires dotted/indexed key conventions (e.g., `scene_0`, `e0.px`) for lists and entities, and raw values cannot contain unescaped newlines.

## Decision Outcome

Chosen option: **Option 3 — `engine::serialization::SaveState` (`key=value` Text Container) and `ProjectManifest` (`project.age`)**.

### Key Architectural Invariants

1. **`SaveState` Key-Value Container (`include/engine/serialization/save_state.h`, `src/engine/serialization/save_state.cpp`)**:
   * Backed by `std::unordered_map<std::string, std::string>` with typed setters (`SetInt`, `SetFloat`, `SetBool`, `SetString`) and fault-tolerant getters (`GetInt`, `GetFloat`, `GetBool`, `GetString`).
   * Numeric getters catch conversion exceptions (`std::stoi` / `std::stof`) and return caller-supplied `default_val` rather than throwing or crashing on malformed/legacy save files; `GetBool` accepts `"true"`/`"1"` and `"false"`/`"0"`.
   * `SerializeToString()` emits `key=value\n` lines; `DeserializeFromString()` splits each non-empty line on the first `'='` character (preserving `'='` characters inside string values), and `SaveToFile` / `LoadFromFile` wrap file stream I/O with boolean error reporting.
2. **`ProjectManifest` (`include/engine/serialization/project_manifest.h`, `src/engine/serialization/project_manifest.cpp`)**:
   * Composes directly atop `SaveState`, serializing `name`, `start_scene`, `scene_count`, and indexed `scene_0`..`scene_{N-1}` entries to/from `project.age`.
3. **Indexed Entity Prefix Convention for `.scene` & `.prefab` Files**:
   * Editor and runtime scene loaders serialize `count` plus per-entity prefixed keys (`e<i>.tag`, `e<i>.has_tf`, `e<i>.px`, `e<i>.has_rb`, `e<i>.has_bc`, etc.) via `SaveState`. Adding new optional component fields stays backward-compatible because missing keys cleanly fall back to component defaults.

### Consequences

* **Positive**:
  * Zero external serialization dependencies and minimal compile cost.
  * `.age`, `.scene`, and `.prefab` files are plain text, trivial to inspect, edit by hand, and review in pull requests.
  * Malformed values or missing keys degrade gracefully to caller defaults without throwing across subsystem boundaries.
* **Negative**:
  * Iterating `std::unordered_map` during `SerializeToString()` does not guarantee deterministic key ordering across standard library implementations.
  * Keys must not contain `'='` or `'\n'`, and string values must not contain raw `'\n'` characters.
* **Compliance**:
  * Verified by `tests/audio_serialization_test.cpp` (`SaveStateTest`, `ProjectManifestTest`), `demos/save_demo`, `demos/showcase_game/project.age`, and `demos/runtime`.
