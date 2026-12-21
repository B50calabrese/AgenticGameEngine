---
name: task-breakdown
description: Protocol for decomposing engine milestones and features into bounded, interface-first spec files under docs/specs/.
---

# Task Breakdown & Spec Scoping Skill

This skill guides the **Orchestrator** in decomposing milestones and features from `TASKS.md` into bounded, atomic feature specs (`docs/specs/<feature>.md`) for the 4-agent pipeline.

---

## 1. Principles of Spec Decomposition

1. **Contract Before Code**:
   Any work touching public headers (`include/engine/`), build targets, or subsystem architecture starts at `status: NEEDS_DESIGN` (`owner: systems`) so public interfaces and ADRs are locked before implementation. Only isolated internal bug fixes skip straight to `status: READY_FOR_CODE` (`owner: coding`).
2. **Bounded `allowed_paths`**:
   Every spec declares explicit `allowed_paths` in YAML frontmatter. Keep each spec narrow (ideally one subsystem or feature slice) so `coding` and `reviewer` operate with minimal blast radius.
3. **Measurable Acceptance Criteria**:
   Every spec's `## Goal & Acceptance Criteria` must specify observable functional behavior, non-functional budgets, edge cases/failure modes, required Google Test coverage, and headless demo expectations (`--frames N` when applicable).

---

## 2. 4-Agent Execution Flow

```text
[1. Plan: orchestrator]
  │  Dissects task, writes docs/specs/<feature>.md + allowed_paths
  │  Sets status: NEEDS_DESIGN (owner: systems) or READY_FOR_CODE (owner: coding)
  ▼
[2. Design: systems]
  │  Defines include/engine/ headers, CMake/Makefile updates, and ADR (if needed)
  │  Locks Architecture & Public API Contract -> status: READY_FOR_CODE (owner: coding)
  ▼
[3. Implement: coding]
  │  Implements src/engine/, tests/, demos/ within allowed_paths
  │  Passes make build, make test, make format, make check -> status: READY_FOR_REVIEW (owner: reviewer)
  ▼
[4. Verify & Finalize: reviewer -> orchestrator]
     reviewer audits diff vs REVIEW.md -> APPROVED (or CHANGES_REQUESTED -> coding)
     orchestrator records ## Changelog & Migration Impact (CHANGELOG.md / docs/migrations/),
     runs engine-documentation skill, updates TASKS.md, commits locally
```

---

## 3. Tracking Active Work in `TASKS.md`

Keep `TASKS.md` concise (under 3 KB): list only active/upcoming roadmap items with links to active `docs/specs/<feature>.md` files, and archive completed milestones/logs to `docs/archive/tasks_archive.md`.
