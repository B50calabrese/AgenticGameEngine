# Active Task Board

Active roadmap and in-flight feature specs for **AgenticGameEngine** (`v0.2.0`).
* **Workflow & Spec State Machine**: [`docs/specs/README.md`](docs/specs/README.md) ([Template](docs/specs/TEMPLATE.md))
* **Context Kit**: [`CONSUMER_AGENTS.md`](CONSUMER_AGENTS.md) | [`AGENT_API.md`](AGENT_API.md) | [`api_manifest.json`](api_manifest.json)
* **Release History & Archives**: [`CHANGELOG.md`](CHANGELOG.md) | [`docs/migrations/v0.2.md`](docs/migrations/v0.2.md) | [`docs/specs/archive/`](docs/specs/archive/) | [`docs/archive/tasks_archive.md`](docs/archive/tasks_archive.md)

---

## 1. Active Feature Specs (`docs/specs/`)

| Spec | Status | Owner | Branch | Summary |
| :--- | :--- | :--- | :--- | :--- |
| [`v02x-token-budget-and-context-kit`](docs/specs/v02x-token-budget-and-context-kit.md) | `APPROVED` | `orchestrator` | `feat/v02x-token-budget-and-context-kit` | Complete: `AGENT_API.md` (13 KB), `api_manifest.json`, `CONSUMER_AGENTS.md`, `pack_context.py` (`make context`), spec archival, `check-consumer`, `ENGINE_DISABLE_DEPRECATED_SHIMS` |

---

## 2. Completed Milestones (Summary)

* **v0.2.x Token-Budget & Context Kit (`DONE`)**: Auto-generated compact API digest + manifest, consumer contract, scoped context packer, archived 21 historical specs, stdlib-only `age_tool.py check-consumer`, and `ENGINE_DISABLE_DEPRECATED_SHIMS` CMake opt-out flag.
* **v0.2.x Runtime & Doc Hardening (`DONE`)**: Lua hot-reload cleanup & isolated per-VM `SaveState`, ECS zero-alloc scratch buffers, `PostProcessor` viewport overload, `UIContext::BeginFrame(Vector2)`, and doc/`render25d` sync.
* **v0.2.0 Architecture Refactor & Minimal 2.5D (`DONE`)**: 4-layer DAG, nested namespaces, split hubs, tutorials `01`–`08`, `CHANGELOG.md`, `docs/migrations/v0.2.md`, strict `make check`, and opt-in `engine::renderer::render25d`.

---

## 3. Latest Handoff Summary

* **2026-12-26 (`v02x-token-budget-and-context-kit`)**: All 7 items implemented and verified (`make format`, `make build`, `make test`, `make check`, `make age-tool-test`). Stopped before `git push`.
* **Next Action**: User review of `feat/v02x-token-budget-and-context-kit` before commit/push/merge.
