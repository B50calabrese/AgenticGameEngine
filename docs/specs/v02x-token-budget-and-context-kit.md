---
feature: v02x-token-budget-and-context-kit
status: APPROVED
owner: orchestrator
allowed_paths:
  - AGENT_API.md
  - api_manifest.json
  - CONSUMER_AGENTS.md
  - CHANGELOG.md
  - CMakeLists.txt
  - Makefile
  - TASKS.md
  - include/engine/
  - tests/core_test.cpp
  - scripts/gen_api_digest.py
  - scripts/pack_context.py
  - scripts/check_docs.py
  - scripts/check_spec_gate.sh
  - tools/age_cli/
  - docs/
---

# Feature Spec: `v02x-token-budget-and-context-kit`

## Goal & Acceptance Criteria

* **Summary**:
  * Reduce prompt/context token budgets for both engine-side agents and downstream submodule client agents while keeping engine version at `0.2.0` and retaining all existing `@deprecated-forwarding-header` shims (with an opt-out CMake flag).
* **Functional Requirements**:
  * [x] **1. Auto-Generated Compact Client API Digest (`AGENT_API.md`, `scripts/gen_api_digest.py`, `make check`)**: Parse canonical `include/engine/` headers (skipping `@deprecated-forwarding-header`, Doxygen boilerplate, and redundant aliases) into a ~10–15 KB `AGENT_API.md`. Wire `--check` freshness validation into `make check`.
  * [x] **2. Machine-Readable Symbol & Scope Manifest (`api_manifest.json`)**: Generated alongside `AGENT_API.md` by `scripts/gen_api_digest.py`, mapping subsystems (`renderer`, `ecs`, `physics`, `scripting`, `ui`, `audio`, `serialization`, `render25d`, plus remaining canonical layers) to exact canonical headers and key types.
  * [x] **3. Downstream Consumer Agent Contract (`CONSUMER_AGENTS.md`)**: ~1–2 KB root ruleset covering read-only `include/engine/`, no `src/` includes, coordinate/UV flips, `RenderLightmap` before `PostProcessor::BeginScene()`, `QueueDestroy` + `FlushDestroyed` outside `View::Each`, `ResetPhysicsContacts()`, `BeginFrame(GetVirtualMousePosition())`, and `check-consumer`.
  * [x] **4. Task-Scoped Context Packer (`scripts/pack_context.py`, `Makefile`)**: Add `make context SCOPE=<scope>` supporting `consumer`, `renderer`, `ecs`, `physics`, `scripting`, `ui`, `audio`, `serialization`, `render25d`, and optional `MAX_BYTES=<N>` (`--max-bytes`).
  * [x] **5. Spec Archival & Doc Deduplication (`docs/specs/archive/`, `docs/`)**: Move approved historical specs to `docs/specs/archive/` (keep `README.md` and `TEMPLATE.md` at `docs/specs/` root), update `scripts/check_docs.py` and `scripts/check_spec_gate.sh`, and deduplicate repeated `0.1.0` migration tables.
  * [x] **6. Static Consumer Anti-Footgun Linter (`tools/age_cli/`, `make age-tool-test`)**: Add stdlib-only `age_tool.py check-consumer` (`--json`) catching deprecated forwarding headers, `RenderLightmap` inside `PostProcessor::BeginScene()`, raw `GetMousePosition()` in `UIContext::BeginFrame()`, and `DestroyEntity()` inside `GetView<...>().Each(...)`.
  * [x] **7. CMake Shim Opt-Out Flag (`CMakeLists.txt`)**: Add `option(ENGINE_DISABLE_DEPRECATED_SHIMS ... OFF)` defining `ENGINE_DISABLE_DEPRECATED_SHIMS` (and guarding `@deprecated-forwarding-header` shims with `#if defined(ENGINE_DISABLE_DEPRECATED_SHIMS) #error ... #endif`).
* **Non-Functional Constraints & Edge Cases**:
  * Keep engine version at `0.2.0` and retain all `@deprecated-forwarding-header` shims by default (`ENGINE_DISABLE_DEPRECATED_SHIMS=OFF`).
  * All Python scripts (`scripts/gen_api_digest.py`, `scripts/pack_context.py`, `tools/age_cli/`) remain strictly stdlib-only.
  * Measure and report exact byte/char reductions before vs. after.
* **Acceptance Criteria**:
  * [x] `AGENT_API.md` is ~10–15 KB and `CONSUMER_AGENTS.md` is ~1–2 KB.
  * [x] `make format`, `make build`, `make test`, `make check`, and `make age-tool-test` all pass.
  * [x] `TASKS.md` (<3 KB) and `CHANGELOG.md` (`[Unreleased]`) updated; stop before `git push`.

---

## Architecture & Public API Contract

* **New Tooling & Root Artifacts**:
  * `AGENT_API.md` (auto-generated via `scripts/gen_api_digest.py`)
  * `api_manifest.json` (auto-generated via `scripts/gen_api_digest.py`)
  * `CONSUMER_AGENTS.md`
  * `scripts/gen_api_digest.py` (stdlib-only, supports `--check`)
  * `scripts/pack_context.py` (stdlib-only, supports `--scope`, `--max-bytes`, `--out`)
  * `tools/age_cli/age_cli/consumer_check.py` (stdlib-only, wired as `age_tool.py check-consumer`)
* **Build / CMake Impact**:
  * `CMakeLists.txt`: add `option(ENGINE_DISABLE_DEPRECATED_SHIMS "Error out when including deprecated 0.1.x forwarding headers" OFF)` and propagate `PUBLIC ENGINE_DISABLE_DEPRECATED_SHIMS=1` when `ON`.
  * `Makefile`: add `context` target (`SCOPE ?= consumer`, `MAX_BYTES ?=`) and wire `python3 scripts/gen_api_digest.py --check` into `check:`.
* **ADR**: None required.

---

## Changelog & Migration Impact

* **Version**: `0.2.0` (unchanged)
* **Changelog Entry**: `CHANGELOG.md` `[Unreleased]` documenting the token-budget & context kit, `check-consumer`, spec archival, and `ENGINE_DISABLE_DEPRECATED_SHIMS`.
* **Migration Guide**: None required (default behavior unchanged).

---

## Implementation & Verification Log

* **Files Created/Modified**:
  * `scripts/gen_api_digest.py`, `AGENT_API.md`, `api_manifest.json` — Stdlib-only generator + compact digest (`13,255` B) and machine-readable manifest (`10,681` B); `--check` wired into `make check`.
  * `CONSUMER_AGENTS.md` — Concise downstream consumer agent ruleset (`2,143` B).
  * `scripts/pack_context.py`, `Makefile` — Stdlib-only scoped context packer with `--max-bytes` truncation; `make context SCOPE=<scope> [MAX_BYTES=<N>]`.
  * `tools/age_cli/age_cli/consumer_check.py`, `tools/age_cli/age_tool.py`, `tools/age_cli/tests/test_age_cli.py`, `tools/age_cli/README.md` — Stdlib-only `check-consumer` (`--json` / `--strict`) catching all 4 footgun rules.
  * `CMakeLists.txt`, 27 `@deprecated-forwarding-header` files under `include/engine/`, `tests/core_test.cpp` — Added `ENGINE_DISABLE_DEPRECATED_SHIMS` (default `OFF`).
  * `docs/specs/archive/` (21 archived specs), `docs/specs/README.md`, `scripts/check_docs.py`, `scripts/check_spec_gate.sh`, `docs/migrations/v0.2.md`, `TASKS.md`, `CHANGELOG.md`.
* **Verification Outputs**:
  * `make format`, `make build`, `make test` (180/180), `make check`, `make age-tool-test` (11/11): PASS.

---

## Review Findings

* No Blockers or Majors; all 7 deliverables verified within `allowed_paths`. Version remains `0.2.0` and all 27 forwarding shims stay enabled by default.
