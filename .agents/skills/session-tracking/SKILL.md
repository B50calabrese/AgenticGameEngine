---
name: session-tracking
description: Protocol for restoring context from AGENTS.md, TASKS.md, and docs/specs/, and keeping TASKS.md concise by archiving completed history.
---

# Cross-Session Task & Spec Tracking Skill

This skill ensures seamless continuity across cold agent invocations and independent sessions.

---

## 1. Cold-Start Restoration (Start of Session)

1. **Read `AGENTS.md`**: Confirm invariants, standard commands, and your agent role's path boundaries.
2. **Check Active Spec (`docs/specs/<feature>.md`) or `TASKS.md`**:
   * If invoked on a specific spec, check its YAML frontmatter (`status` and `owner`). **If `owner` does not match your role, stop immediately and report the current `status` and `owner`.**
   * If invoked as `orchestrator` for planning, inspect `TASKS.md` and `docs/specs/` to locate active or next-up work.
3. **Verify Working Tree**:
   * Run `git status -s` and `git branch --show-current` to confirm clean branch state before making changes.

---

## 2. Spec-Driven State Updates

* All in-flight feature handoffs live in `docs/specs/<feature>.md` (`NEEDS_DESIGN` -> `READY_FOR_CODE` -> `READY_FOR_REVIEW` -> `CHANGES_REQUESTED` / `APPROVED`).
* `TASKS.md` tracks only active/upcoming roadmap items and links to active specs in `docs/specs/`.

---

## 3. Archival & Session Wrap-Up (`orchestrator`)

* Keep `TASKS.md` **under 3 KB** at all times.
* When a feature or milestone reaches `status: APPROVED` and its wiki docs are synced:
  1. Move completed milestone entries and historical session summaries into `docs/archive/tasks_archive.md`.
  2. Update `TASKS.md` with the concise current status and next active priorities.
