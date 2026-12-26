# Feature Spec State Machine & Handoff Contract (`docs/specs/`)

Every non-trivial feature, refactor, or bug fix in **AgenticGameEngine** is coordinated through a single spec artifact at `docs/specs/<feature>.md` (created from [TEMPLATE.md](TEMPLATE.md)). This file acts as the shared state machine and cold-start handoff contract across the 4-agent pipeline (`orchestrator`, `systems`, `coding`, `reviewer`). Completed `APPROVED` historical specs are moved into `docs/specs/archive/` so active root `docs/specs/` stays minimal for cold-start agents.

---

## 1. Cold-Start Turn Rule (Mandatory)

Any agent invoked on `docs/specs/<feature>.md` **must read the YAML frontmatter first**:

1. Verify `owner` matches your agent role (`orchestrator`, `systems`, `coding`, or `reviewer`).
2. Verify `status` matches an actionable state for your role.
3. **Stop-on-Mismatch**: If `owner` does not match your role, **stop immediately** without modifying any files and report the spec's current `status` and `owner`.
4. **Scope Enforcement**: Never create or edit files outside `docs/specs/<feature>.md` that are not matched by `allowed_paths` (enforced by `scripts/check_spec_gate.sh` and CI).

---

## 2. Required YAML Frontmatter

```yaml
---
feature: <kebab-case-name>
status: NEEDS_DESIGN # NEEDS_DESIGN | READY_FOR_CODE | READY_FOR_REVIEW | CHANGES_REQUESTED | APPROVED
owner: systems       # orchestrator | systems | coding | reviewer
allowed_paths:
  - include/engine/<subsystem>/
  - src/engine/<subsystem>/
  - tests/<subsystem>_test.cpp
---
```

### `allowed_paths` Semantics
* Entries are repository-relative file paths (exact match) or directory prefixes ending with `/` (prefix match).
* Only `orchestrator` (at creation) and `systems` (during `NEEDS_DESIGN`) may define or expand `allowed_paths`.
* `coding` must confine all source, test, and demo edits strictly to `allowed_paths`.

---

## 3. State Machine & Transitions

```mermaid
stateDiagram-v2
    [*] --> NEEDS_DESIGN: orchestrator creates spec (owner = systems)
    [*] --> READY_FOR_CODE: orchestrator creates internal bugfix spec (owner = coding)
    NEEDS_DESIGN --> READY_FOR_CODE: systems locks API & ADR (owner = coding)
    READY_FOR_CODE --> READY_FOR_REVIEW: coding passes build/test/format (owner = reviewer)
    READY_FOR_REVIEW --> CHANGES_REQUESTED: reviewer finds Blocker/Major (owner = coding)
    CHANGES_REQUESTED --> READY_FOR_REVIEW: coding resolves findings (owner = reviewer)
    READY_FOR_REVIEW --> APPROVED: reviewer passes all gates (owner = orchestrator)
    APPROVED --> [*]: orchestrator syncs wiki, updates TASKS.md, commits
```

| Current `status` | Active `owner` | Required Actions | Next `status` (`owner`) |
| :--- | :--- | :--- | :--- |
| *(New Work)* | `orchestrator` | Dissect task (`task-breakdown`), write `## Goal & Acceptance Criteria`, set initial `allowed_paths`. | `NEEDS_DESIGN` (`systems`) or `READY_FOR_CODE` (`coding` for header-free bug fixes) |
| `NEEDS_DESIGN` | `systems` | Author/update `include/engine/` headers, build files, and ADRs (`docs/adr/`). Lock `## Architecture & Public API Contract` and finalize `allowed_paths`. | `READY_FOR_CODE` (`coding`) |
| `READY_FOR_CODE` | `coding` | Implement `src/engine/`, `tests/`, and `demos/` within `allowed_paths`. Pass `make build`, `make test`, `make format` and log outputs in `## Implementation & Verification Log`. | `READY_FOR_REVIEW` (`reviewer`) |
| `READY_FOR_REVIEW` | `reviewer` | Read-only audit of `git diff` against root `REVIEW.md` and `allowed_paths`. Clear resolved items and record findings in `## Review Findings`. | `APPROVED` (`orchestrator`) or `CHANGES_REQUESTED` (`coding`) |
| `CHANGES_REQUESTED` | `coding` | Resolve all `Blocker` and `Major` items in `## Review Findings`, re-run `make build`, `make test`, `make format`, and update verification log. | `READY_FOR_REVIEW` (`reviewer`) |
| `APPROVED` | `orchestrator` | Run `engine-documentation` skill to sync `docs/`, verify `scripts/check_spec_gate.sh`, update `TASKS.md`, and create local commit for user review. | *(Merged / Archived)* |

---

## 4. Required Spec Sections

Every `docs/specs/<feature>.md` file must retain the four canonical sections from [TEMPLATE.md](TEMPLATE.md):

1. `## Goal & Acceptance Criteria` — Authored by `orchestrator`.
2. `## Architecture & Public API Contract` — Authored and locked by `systems` (or marked `N/A — internal bug fix; public API unchanged` when routed directly to `READY_FOR_CODE`).
3. `## Implementation & Verification Log` — Populated by `coding` with changed files and outputs from `make build`, `make test`, and `make format`.
4. `## Review Findings` — Populated by `reviewer` using `Blocker`, `Major`, and `Nit` severities defined in `REVIEW.md`; cleared of resolved items on re-review.
