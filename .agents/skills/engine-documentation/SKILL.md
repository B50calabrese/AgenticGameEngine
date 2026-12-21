---
name: engine-documentation
description: Post-approval skill (invoked after status: APPROVED) for synchronizing the living documentation wiki, subsystem pages, consumer guides, and Doxygen comments.
---

# Engine Documentation & Living Wiki Skill

This post-approval skill is invoked by `orchestrator` **after** a spec reaches `status: APPROVED` (`owner: orchestrator`) whenever a change introduces a new subsystem, modifies public APIs in `include/engine/`, alters architecture, or updates build/submodule behavior. It is the **single source of truth** for wiki maintenance.

---

## 1. Living Wiki Layout (`docs/`)

```text
docs/
├── README.md                  # Master Wiki Portal & Navigation Index
├── architecture/              # High-level topology & layer boundaries (overview.md)
├── subsystems/                # Per-subsystem API, usage, & invariant pages
├── guides/                    # Downstream integration guides (submodule_guide.md)
├── specs/                     # Feature spec state machine (README.md, TEMPLATE.md, <feature>.md)
├── archive/                   # Archived milestones & historical session logs (tasks_archive.md)
├── standards/                 # Thin pointers to canonical skills & REVIEW.md
└── adr/                       # Architecture Decision Records (README.md, XXXX-title.md)
```

---

## 2. Standard Subsystem Wiki Template (`docs/subsystems/<name>.md`)

```markdown
# [Subsystem Name] Subsystem

[One-sentence overview of the subsystem's responsibility]

* **Status**: [Proposed | In Progress | Active & Implemented]
* **Public Headers**: `include/engine/<subsystem>/`
* **Internal Source**: `src/engine/<subsystem>/`
* **Tests**: `tests/<subsystem>_test.cpp`

---

## 1. Architectural Role & Responsibilities
## 2. Public API & Key Classes
## 3. Usage Example (compilable C++17 snippet)
## 4. Invariants, Threading & Memory Ownership
## 5. Related ADRs
```

---

## 3. Post-Approval Synchronization Checklist

Before closing an `APPROVED` feature in `TASKS.md`:

1. **Subsystem Page (`docs/subsystems/<name>.md`)**: Document purpose, public headers, compilable C++17 usage snippet, and ownership/lifetime invariants.
2. **Architecture Overview (`docs/architecture/overview.md`)**: Update if subsystem layering or data flow changed.
3. **Master Portal (`docs/README.md`)**: Ensure every new or renamed doc page is linked using valid **relative markdown links** (e.g., `[Core](subsystems/core.md)`).
4. **Consumer Impact (`docs/guides/submodule_guide.md` / `README.md`)**: Update if CMake options, targets, or initialization APIs changed.
5. **ADR Verification (`docs/adr/README.md`)**: Confirm any ADR created during `NEEDS_DESIGN` is indexed.
6. **Changelog & Migrations (`CHANGELOG.md`, `docs/migrations/`)**: For any public API change under `include/engine/`, add the `CHANGELOG.md` entry (with `Migration (Breaking)` `Old -> New` table if applicable) and create/update `docs/migrations/vX.Y.md` on breaking or deprecation releases.
7. **Automated Gate (`make check`)**: Run `make check` (`scripts/check_architecture.py` + `scripts/check_docs.py`) and confirm zero errors before closing the spec.
