# Agentic Game Engine — Root Agent Contract

Lightweight C++17 / OpenGL 2D+ game engine with Lua 5.4 scripting, built for clean consumption as a **git submodule** (`engine::engine`).

## 1. Universal Invariants
* **Language & Style**: C++17, strict Google C++ Style (`.clang-format`), braces `{}` on all control blocks, output params via non-const pointers (`T*`), read-only inputs via `const T&`, `namespace engine` (never `using namespace` in headers).
* **Memory & Ownership**: Strict RAII (`std::unique_ptr` / `std::shared_ptr`). No raw owning pointers or manual `new`/`delete`. Zero heap allocations in hot frame loops (`Update`/`Render`).
* **Submodule Isolation**: Public headers in `include/engine/` must remain clean and self-contained—never leak GLFW, OpenGL/GLAD, Dear ImGui, Lua, `miniaudio`, or internal `src/` headers.
* **Acyclic Layering**: Strictly one-way include DAG: **Layer 0** (`core/`, `math/`, `platform/`) → **Layer 1** (`input/`, `audio/`, `assets/`, `ui/`, `serialization/`, `renderer/`) → **Layer 2** (`ecs/`, `physics/`, `scripting/`, `debug/`) → **Layer 3** (`app/`). Reverse-layer includes are forbidden (`scripts/check_architecture.py`).
* **Const-Correctness & Static Facades**: Zero `const_cast` in engine code, zero raw-pointer static caches (key by `Registry::LifetimeHandle()`), and deterministic `Shutdown()`/`Reset()` lifecycles on static facades.
* **Versioning & Migrations**: Record every public API change in root `CHANGELOG.md` (Keep a Changelog + SemVer, `Old -> New` table on breaking/deprecated items) and author `docs/migrations/vX.Y.md` on breaking/deprecation releases.
* **Prior Art**: `curl` access to `B50calabrese/GameEngine` is permitted as historical context only—never treat it as a gold standard.
* **Git Safety**: Never commit directly to `main` during feature work, and **never run `git push`** without explicit user review and approval.

## 2. Standard Commands
* `make build` — Configure CMake and compile engine, tests, and demos.
* `make test` — Build and run the Google Test suite via `ctest`.
* `make check` — Run automated architecture DAG/hygiene (`scripts/check_architecture.py`) and docs checks (`scripts/check_docs.py`).
* `make docs-check` — Validate Markdown links, stale tokens, and documented header symbols.
* `make sprite-pipeline-test` — Run Python 3 + Pillow unit tests for `tools/sprite_pipeline/sprite_pack.py`.
* `make demo` — Build and launch the sandbox demo (demos support `--frames N` headless mode).
* `make format` — Format `include/`, `src/`, `tests/`, `demos/`, and `tools/` with `clang-format`.

## 3. 4-Agent Pipeline & Spec State Machine
All non-trivial work flows through `docs/specs/<feature>.md`. **Stop-on-Mismatch**: If a spec's YAML `owner` does not match your role, stop immediately and report `status` and `owner`.

| Agent | Trigger `status` | Owned Paths | Forbidden Edits | Next `status` (`owner`) |
| :--- | :--- | :--- | :--- | :--- |
| `orchestrator` | New / `APPROVED` | `TASKS.md`, `docs/specs/`, `docs/` | `include/`, `src/`, `tests/`, `demos/`, `tools/` | `NEEDS_DESIGN` (`systems`) or `READY_FOR_CODE` (`coding`) |
| `systems` | `NEEDS_DESIGN` | `include/engine/`, `CMakeLists.txt`, `Makefile`, `docs/adr/`, spec | `src/`, `tests/`, `demos/`, `tools/` | `READY_FOR_CODE` (`coding`) |
| `coding` | `READY_FOR_CODE`, `CHANGES_REQUESTED` | `src/engine/`, `tests/`, `demos/`, `tools/` (in `allowed_paths`), spec | Outside `allowed_paths`, locked headers | `READY_FOR_REVIEW` (`reviewer`) |
| `reviewer` | `READY_FOR_REVIEW` | `docs/specs/<feature>.md` (`## Review Findings` + state only) | All code, header, build, & wiki files | `APPROVED` (`orchestrator`) or `CHANGES_REQUESTED` (`coding`) |

## 4. Canonical References
* **Spec State Machine & Template**: `docs/specs/README.md`, `docs/specs/TEMPLATE.md`
* **Review & CI Gate Rules**: `REVIEW.md`, `scripts/check_spec_gate.sh`
* **On-Demand Skills**: `.agents/skills/` (`google-cpp-style`, `code-optimization`, `task-breakdown`, `engine-documentation`, `session-tracking`)
* **Active Backlog & Wiki**: `TASKS.md`, `docs/README.md`

## 5. Composite Sprites & Packing Toolchain
* **ECS-Agnostic Core Runtime (`include/engine/renderer/`)**: Use standalone `CompositeSprite`, `RigRegistry`, `VisualCatalog`, `EquipVisual` / `EquipVisualByName`, `AdvanceCompositeAnimation`, `BuildCompositeDrawList`, and `SubmitCompositeQuads` / `SubmitCompositeSprite` for layered sprites without requiring ECS (`include/engine/ecs/composite_sprite_component.h` provides an optional thin ECS adapter).
* **Developer Sprite Packing CLI (`tools/sprite_pipeline/sprite_pack.py`)**: Guide downstream sprite workflows through `init-rig` -> `preview` -> `normalize` / `equip` -> `build` (`docs/guides/composite_sprites_and_packing.md`). Keep `tools/age_cli/` stdlib-only.
