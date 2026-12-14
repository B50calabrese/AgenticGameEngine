---
feature: tier1-gameplay-sandbox-demo
status: APPROVED
owner: orchestrator
allowed_paths:
  - demos/tech/gameplay_sandbox/
  - demos/CMakeLists.txt
  - demos/README.md
  - README.md
  - Makefile
---

# Feature Spec: `tier1-gameplay-sandbox-demo`

## Goal & Acceptance Criteria

* **Summary**:
  * Add `tech_gameplay_sandbox` (`demos/tech/gameplay_sandbox/main.cpp`) and `make tech-gameplay` to interactively showcase all Tier 1 Quick Wins (`DebugDraw2D`, `SceneManager` overlay stack, `Application` `time_scale`, `TimerManager`, seeded `Random`, `kOneWay` platforms & `drag`, camera-culled `TilemapSystem::Render`, `ComputeParallaxPosition`, and `ComputeYSortZ`).
* **Acceptance Criteria**:
  * [x] `make format`, `make build`, `make test`, `make docs-check`, `./build/demos/tech_gameplay_sandbox --frames 10`, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* Uses existing public engine APIs only (`include/engine/engine.h`, `include/engine/renderer/font.h`).

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: `PASS`
  * `make build`: `PASS` (`tech_gameplay_sandbox` compiled & linked)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 135`)
  * `make docs-check`: `PASS` (`62 markdown files checked, 24 headers verified`)
  * `./build/demos/tech_gameplay_sandbox --frames 10`: `PASS` (exit 0)
  * `./scripts/check_spec_gate.sh`: `PASS`

---

## Review Findings

* Approved.
