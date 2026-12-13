---
feature: dev-tooling-cli
status: APPROVED
owner: orchestrator
allowed_paths:
  - tools/age_cli/
  - Makefile
---

# Feature Spec: `dev-tooling-cli`

## Goal & Acceptance Criteria

* **Summary**:
  * Add a standalone Python 3 standard-library developer CLI tooling plugin under `tools/age_cli/` to streamline sprite-sheet/atlas conversion, tilemap/collider inspection, Lua entity script scaffolding, and `.age`/`.scene`/asset validation without adding runtime dependencies to `src/engine/` or `include/engine/`.
* **Functional Requirements**:
  * [x] `atlas-convert`: Convert atlas JSON manifests (grid clips and pixel sub-rects with optional `--half-texel-inset`) to `.scene` `SpriteComponent` snippets, C++17 `SpriteAnimation` snippets, or normalized OpenGL bottom-left UV JSON.
  * [x] `tilemap-inspect`: Parse `.scene` `TilemapComponent` entities (or standalone JSON tilemaps), preview ASCII layers (`--ascii`), and bake greedy AABBs matching `engine::renderer::BakeTilemapColliders` (`--export-json`, `--json`).
  * [x] `scaffold-lua`: Generate grounded Lua 5.4 scripts (`actor`, `hierarchy-node`, `trigger`) using `on_create()`, `on_update(dt)`, `engine.on_self`, `engine.emit_up`, `engine.emit_down`, and `engine.play_anim`, with safe overwrite protection.
  * [x] `validate`: Validate `.age` manifests, `.scene` hierarchy/camera/tilemap/sprite invariants, referenced assets, and static Lua API usage (`--strict`, `--json`).
* **Non-Functional Constraints & Edge Cases**:
  * Zero external Python dependencies (stdlib only); zero changes to `src/engine/` or `include/engine/`.
* **Acceptance Criteria**:
  * [x] `python3 -m unittest discover -s tools/age_cli/tests -v` passes all unit tests.
  * [x] Smoke tests against `demos/editor_samples/level1.scene` and `make test` pass.
  * [x] `./scripts/check_spec_gate.sh` passes with `allowed_paths` respected.

---

## Architecture & Public API Contract

* **Subsystem & Surface**:
  * Standalone CLI under `tools/age_cli/age_tool.py` + `tools/age_cli/age_cli/` modules; grounded strictly in `include/engine/` and `src/engine/` contracts (`SaveState`, `SceneSerializer`, `ProjectManifest`, `SpriteAnimation`, `Tilemap`/`Tileset`, `LuaState`).
* **Build / ADR Impact**:
  * CMake / Makefile changes: Added `age-tool-test` target to `Makefile`; no CMake changes.
  * ADR: None required (strictly offline developer tooling outside core engine runtime).

---

## Implementation & Verification Log

* **Files Modified**:
  * `tools/age_cli/` — Standalone Python CLI tool, library modules, README, and unittest suite.
  * `Makefile` — Added `age-tool-test` target.
* **Verification Outputs**:
  * `make age-tool-test` (`python3 -m unittest discover -s tools/age_cli/tests -v`): `PASS` (`Ran 6 tests`, `OK`)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 125`)
  * `./scripts/check_spec_gate.sh`: `PASS`

---

## Review Findings

* Approved with zero changes to core engine runtime (`src/engine/`, `include/engine/`).
