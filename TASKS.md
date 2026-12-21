# Active Task Board

Active roadmap and in-flight feature specs for **AgenticGameEngine** (`v0.2.0`).
* **Workflow & Spec State Machine**: [`docs/specs/README.md`](docs/specs/README.md) ([Template](docs/specs/TEMPLATE.md))
* **Release History & Migrations**: [`CHANGELOG.md`](CHANGELOG.md) | [`docs/migrations/v0.2.md`](docs/migrations/v0.2.md)
* **Completed History (Milestones 0–11 & Session Logs)**: [`docs/archive/tasks_archive.md`](docs/archive/tasks_archive.md)

---

## 1. Active Feature Specs (`docs/specs/`)

| Spec | Status | Owner | Branch | Summary |
| :--- | :--- | :--- | :--- | :--- |
| [`v020-repo-wide-refactor`](docs/specs/v020-repo-wide-refactor.md) | `APPROVED` | `orchestrator` | `refactor/v0.2.0-architecture-and-governance` | Complete: v0.2.0 4-layer DAG, nested namespaces, split hubs, facade hardening, tutorials `01`–`08`, `CHANGELOG.md` + `docs/migrations/v0.2.md`, strict `make check` CI gate |

---

## 2. Completed Milestones (Summary)

* **v0.2.0 Architecture Refactor (`DONE`)**: 4-layer acyclic DAG (`core/math/platform` → `input/audio/assets/ui/serialization/renderer/{hal,draw2d,effects,sprites,tilemap}` → `ecs/physics/scripting/debug` → `app`), zero `const_cast`, lifetime-safe physics contact cache, split hubs, 1:1 paired tutorials `01`–`08`, `CHANGELOG.md`, `docs/migrations/v0.2.md`, and strict `make check`.
* **Milestones 12–15 (`DONE`)**: `REND-06..11`, `AUD-02`, `UI-02`, `PHYS-02`, Tier 1–2 gameplay/audio/importers, world-rendering primitives, Emberkeep showcase, and composite sprite pipeline.
* **ADRs**: `0001`–`0019` (duplicate `0017` renumbered to `0018`; v0.2.0 contract locked in [ADR 0019](docs/adr/0019-repo-wide-package-layering-versioning-and-governance.md)).

---

## 3. Latest Handoff Summary

* **2026-12-21 (`v020-repo-wide-refactor` — All 8 slices complete)**:
  * Bumped version to `0.2.0` (`CMakeLists.txt`, `src/engine/core/version.cpp`, `tests/core_test.cpp`).
  * Added root `CHANGELOG.md`, `docs/migrations/v0.2.md`, and enabled strict mode by default in `scripts/check_docs.py`.
  * Added & verified paired runnable tutorials `05`–`08` (`make tut-05..08`, all `tut-01..08` passing `--frames 5`).
* **Next Action**: User review of branch `refactor/v0.2.0-architecture-and-governance`, then commit/merge to `main` and tag `v0.2.0` (only upon explicit user approval).
