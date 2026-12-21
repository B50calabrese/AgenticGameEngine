---
feature: <kebab-case-name>
status: NEEDS_DESIGN # NEEDS_DESIGN | READY_FOR_CODE | READY_FOR_REVIEW | CHANGES_REQUESTED | APPROVED
owner: systems       # orchestrator | systems | coding | reviewer
allowed_paths:
  - include/engine/<subsystem>/
  - src/engine/<subsystem>/
  - tests/<subsystem>_test.cpp
---

# Feature Spec: `<kebab-case-name>`

## Goal & Acceptance Criteria

* **Summary**:
  * <Concise statement of what problem this feature/fix solves and why.>
* **Functional Requirements**:
  * [ ] <Observable engine or gameplay behavior 1>
  * [ ] <Observable engine or gameplay behavior 2>
* **Non-Functional Constraints & Edge Cases**:
  * <Memory/allocation budget, platform portability, invalid input handling, headless `--frames N` demo support if applicable.>
* **Acceptance Criteria**:
  * [ ] Public headers (if touched) remain free of GLFW/OpenGL/ImGui leakage.
  * [ ] Unit tests added/updated in `tests/` and passing via `make test`.
  * [ ] `make build` and `make format` complete cleanly with zero edits outside `allowed_paths`.

---

## Architecture & Public API Contract

*(Filled and locked by `systems` during `NEEDS_DESIGN`. Mark `N/A — internal bug fix` if routed directly to `READY_FOR_CODE`.)*

* **Subsystem & Header Surface**:
  * `include/engine/<subsystem>/<header>.h`
* **Key Types, Signatures & Ownership (RAII)**:
  ```cpp
  namespace engine::<subsystem> {
  // Locked public declarations and ownership invariants
  }  // namespace engine::<subsystem>
  ```
* **Build / ADR Impact**:
  * CMake / Makefile changes: <None or exact targets>
  * ADR: <`docs/adr/XXXX-title.md` or `None required`>

---

## Changelog & Migration Impact

* **Version**: `<unchanged / X.Y.Z -> X.Y.Z>`
* **Changelog Entry**: `<None (internal) or CHANGELOG.md [X.Y.Z] summary + Old -> New mapping>`
* **Migration Guide**: `<None or docs/migrations/vX.Y.md>`

---

## Implementation & Verification Log

*(Filled by `coding` before transitioning to `READY_FOR_REVIEW`.)*

* **Files Modified**:
  * `<path>` — <brief summary>
* **Verification Outputs**:
  * `make build`: `<PASS / summary>`
  * `make test`: `<PASS / X/X tests passed>`
  * `make format`: `<PASS / summary>`

---

## Review Findings

*(Filled by `reviewer` using `Blocker`, `Major`, and `Nit` severities from `REVIEW.md`. Clear resolved items on re-review.)*

* _Pending review._
