---
feature: tier2-2c-audio-buses-importers
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/audio/audio_engine.h
  - src/engine/audio/audio_engine.cpp
  - src/engine/scripting/lua_state.cpp
  - tests/audio_serialization_test.cpp
  - tests/lua_test.cpp
  - tools/age_cli/age_cli/atlas_convert.py
  - tools/age_cli/age_cli/map_import.py
  - tools/age_cli/age_tool.py
  - tools/age_cli/README.md
  - tools/age_cli/tests/test_age_cli.py
---

# Feature Spec: `tier2-2c-audio-buses-importers`

## Goal & Acceptance Criteria

* **Summary**:
  * Add independent SFX/Music audio bus volumes, non-destructive `PauseMusic`/`ResumeMusic`/`PauseAll`/`ResumeAll`, and 2D spatial listener + `PlaySfxAt` panning/attenuation to `AudioEngine` and `LuaState` bindings.
  * Extend `tools/age_cli/` (Python 3 stdlib-only) with auto-detected Aseprite JSON sprite-sheet parsing (`atlas-convert`) and a new `import-map` subcommand converting Tiled `.tmj` and LDtk `.ldtk` levels into `SceneSerializer`-compatible `.scene` files.
* **Acceptance Criteria**:
  * [x] `AudioEngine` supports SFX/Music bus volumes, pause/resume without resetting stream cursor, pan reset in `PlaySfx`, and deterministic `ComputeSpatialAudioParams` / `PlaySfxAt` under `ma_backend_null`.
  * [x] `LuaState` exposes `engine.set_sfx_volume`, `engine.set_music_volume`, `engine.pause_music`, `engine.resume_music`, `engine.set_listener_position`, and `engine.play_sfx_at`.
  * [x] `tools/age_cli` imports Aseprite JSON (Array & Hash + `frameTags`) and Tiled `.tmj` / LDtk `.ldtk` maps passing `tilemap-inspect` and `validate --strict`.
  * [x] `make format`, `make build`, `make test`, `make age-tool-test`, `make docs-check`, headless demo, header hygiene check, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* `include/engine/audio/audio_engine.h`: `SpatialAudioParams`, `AudioEngine::PlaySfxAt`, `PauseMusic`, `ResumeMusic`, `IsMusicPaused`, `GetMusicVolume`, `SetSfxVolume`, `GetSfxVolume`, `PauseAll`, `ResumeAll`, `SetListenerPosition`, `GetListenerPosition`, `ComputeSpatialAudioParams`.
* `tools/age_cli/`: `import-map` subcommand (`map_import.py`) and Aseprite JSON detection in `atlas_convert.py`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: PASS
  * `make build`: PASS
  * `make test`: `100% tests passed, 0 tests failed out of 144`
  * `make age-tool-test`: `Ran 9 tests` (`OK`)
  * `make docs-check`: `docs-check PASS (65 markdown files checked, 24 headers verified)`
  * `./build/demos/tech_visuals_audio --frames 5`: PASS (exit 0)
  * Header hygiene check (`include/engine/`): PASS (0 vendor includes / `using namespace`)

---

## Review Findings

* Approved.
