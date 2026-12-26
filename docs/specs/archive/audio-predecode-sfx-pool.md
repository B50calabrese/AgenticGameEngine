---
feature: audio-predecode-sfx-pool
status: APPROVED
owner: orchestrator
allowed_paths:
  - src/engine/audio/audio_engine.cpp
  - tests/audio_serialization_test.cpp
---

# Feature Spec: `audio-predecode-sfx-pool`

## Goal & Acceptance Criteria

* **Summary**:
  * Eliminate main-thread frame hitches in `AudioEngine::PlaySfx` by resolving and pre-decoding SFX buffers once in `AudioEngine::LoadSound` (with path deduplication) and playing from a fixed pre-allocated `ma_sound` voice pool per handle via `ma_sound_init_copy` + `ma_sound_seek_to_pcm_frame`, preserving `include/engine/audio/audio_engine.h` verbatim.
* **Functional Requirements**:
  * [x] Perform file existence check, synth WAV generation fallback, and `ma_sound_init_from_file(..., MA_SOUND_FLAG_DECODE, ...)` once inside `LoadSound(path)`.
  * [x] Deduplicate repeated `LoadSound(path)` calls on identical paths.
  * [x] Execute `PlaySfx()` with zero `std::filesystem::exists` calls, zero disk opens/decodes, zero heap allocations, and zero `ma_sound_uninit` calls via an 8-voice `ma_sound` pool with round-robin stealing.
  * [x] Preserve volume clamp `[0.0f, 2.0f]`, pitch clamp `[0.25f, 4.0f]`, `SetMasterVolume`, `GetActiveVoiceCount`, null backend fallback, and clean `Shutdown()` teardown before `ma_engine_uninit()`.
* **Acceptance Criteria**:
  * [x] `include/engine/audio/audio_engine.h` signatures remain unchanged.
  * [x] Unit tests in `tests/audio_serialization_test.cpp` verify deduplication, overlapping SFX playback, voice stealing, master volume 0, shutdown cleanup, and post-shutdown safety.
  * [x] Zero compiler warnings under `-Wall -Wextra -Wpedantic -Werror`, `make test` 100% passing, `clang-format --dry-run --Werror`, and `./scripts/check_spec_gate.sh` passing.

---

## Architecture & Public API Contract

* N/A — internal performance & resource lifecycle optimization; `include/engine/audio/audio_engine.h` unchanged.

---

## Implementation & Verification Log

* **Files Modified**:
  * `src/engine/audio/audio_engine.cpp`
  * `tests/audio_serialization_test.cpp`
* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: pass (exit 0).
  * `make build` & `make test`: `121/121` tests passing (`100% tests passed, 0 tests failed`).
  * `c++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsyntax-only` on `src/engine/audio/audio_engine.cpp` (with `-isystem build/_deps/miniaudio-src`): exit 0 (zero warnings).

---

## Review Findings

* **Blocker**: None.
* **Major**: None.
* **Nit**: None.
