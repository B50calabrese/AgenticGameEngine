---
feature: docs-api-sync-and-tutorials
status: APPROVED
owner: orchestrator
allowed_paths:
  - README.md
  - demos/README.md
  - docs/
  - Doxyfile
  - scripts/check_docs.py
  - Makefile
---

# Feature Spec: `docs-api-sync-and-tutorials`

## Goal & Acceptance Criteria

* **Summary**:
  * Synchronize API docs, architecture guides, coordinate/pattern references, and end-to-end system tutorials with the current `include/engine/` and `src/engine/` codebase (fixed-timestep `Application` + `SceneManager`, pre-decoded `AudioEngine` SFX pool, `Camera2DComponent` serialization, multi-layer `Tilemap` + `TilemapSystem`, non-uniform `SpriteFrame` + `"anim_frame"`, and `tools/age_cli/`), and add `Doxyfile` + automated `scripts/check_docs.py` validation (`make docs-check`, `make docs`).
* **Functional Requirements**:
  * [x] Sync `docs/subsystems/core.md`, `docs/subsystems/audio_serialization.md`, `docs/architecture/overview.md`, `docs/guides/lua_scripting_reference.md`, `README.md`, `demos/README.md`, `docs/README.md`, and `docs/tutorials/README.md`.
  * [x] Add `docs/guides/coordinates_and_patterns.md` covering bottom-left vs. top-left Y-down, `stbi_set_flip_vertically_on_load(1)` OpenGL UV conversion, `Camera2D` screen/world transforms, and Standalone vs. ECS patterns.
  * [x] Add `docs/tutorials/05_end_to_end_systems.md` showing end-to-end usage of major systems and `age_cli` tooling.
  * [x] Add `Doxyfile`, `scripts/check_docs.py`, and `Makefile` targets (`docs-check`, `docs`).
* **Acceptance Criteria**:
  * [x] `make docs-check` passes with zero broken links, stale API tokens, or missing header symbols.
  * [x] `make docs` exits cleanly without breaking CMake builds.
  * [x] `make test`, `make age-tool-test`, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* N/A — documentation, Doxygen config, and doc validation script only; zero C++ header or runtime changes.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make docs-check`: `PASS` (`56 markdown files checked, 17 headers verified`)
  * `make docs`: `PASS` (`doxygen not installed; skipping HTML generation`, exit 0)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 126`)
  * `make age-tool-test`: `PASS` (`Ran 6 tests`, `OK`)

---

## Review Findings

* Approved: documentation & doc-validation scope strictly within `allowed_paths`.
