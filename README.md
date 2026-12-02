# Agentic Game Engine

A lightweight, modern C++17 and OpenGL game engine architected for 2D games with multi-dimensional extensibility (2.5D/3D), first-class Lua 5.4 scripting support, and built from the ground up to be cleanly consumable as a **git submodule**.

---

## Key Architectural Principles

* **Submodule-First Design**: Embedded seamlessly into downstream game repositories. Public headers in `include/` are strictly decoupled from internal implementation in `src/`, preventing GLFW, OpenGL/GLAD, or ImGui header pollution in consumer projects.
* **Modern CMake & Ergonomic Makefile**: Provides a namespaced CMake target (`engine::engine`) for consumers and a top-level `Makefile` for one-command developer convenience (`make build`, `make test`, `make demo`, `make format`).
* **2D-Focused with Multi-Dimensional Extensibility**: Optimized for 2D sprites, UI, physics, and batch rendering, while structuring math primitives, transform hierarchies, and cameras to generalize to 2.5D or 3D.
* **Strict Google C++17 & RAII Standards**: Enforces the Google C++ Style Guide (`.clang-format`), strict RAII ownership, and deterministic code review rules ([REVIEW.md](REVIEW.md)).
* **4-Agent Spec State Machine & CI Guardrails**: Coordinated across four focused roles (`orchestrator`, `systems`, `coding`, `reviewer`) via feature specs in [`docs/specs/`](docs/specs/README.md), Architecture Decision Records ([`docs/adr/`](docs/adr/)), and automated GitHub Actions CI ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)).

---

## Prerequisites

* **Compiler**: C++17 compatible compiler (GCC 9+, Clang 10+, MSVC 2019+)
* **Build System**: CMake 3.16+ and GNU Make
* **System Packages (Linux)**:
  ```bash
  sudo apt update && sudo apt install -y build-essential cmake libglfw3-dev libgl-dev clang-format
  ```
  *(Note: If GLFW is not installed on the system, CMake will automatically download and build it via `FetchContent` when X11 headers are available).*

---

## Quick Start (Standalone Engine Development)

The top-level `Makefile` provides immediate commands for building, testing, and formatting:

```bash
# Build the engine static library, tests, and demos
make build

# Run Google Test unit test suite
make test

# Launch the sandbox consumer demo
make demo

# Run Google C++ clang-format across include/, src/, tests/, and demos/
make format

# Clean build artifacts
make clean
```

---

## Consuming the Engine as a Git Submodule

Downstream game developers can embed this engine into any Git repository in three simple steps:

### 1. Add Submodule
From your game repository root:
```bash
git submodule add https://github.com/B50calabrese/AgenticGameEngine.git third_party/engine
```

### 2. Configure Your Game's `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.16)
project(MyGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add the engine submodule
add_subdirectory(third_party/engine)

# Link your game to engine::engine
add_executable(MyGame src/main.cpp)
target_link_libraries(MyGame PRIVATE engine::engine)
```

### 3. Write Your Game Entrypoint (`src/main.cpp`)
```cpp
#include <engine/engine.h>

int main() {
  engine::core::Log::Initialize();
  ENGINE_LOG_INFO("Hello from MyGame! Engine Version: " + engine::GetVersionString());
  return 0;
}
```

For full integration details, see the **[Submodule Consumer Guide](docs/guides/submodule_guide.md)** or explore the **[Documentation Wiki](docs/README.md)**.

---

## Project Structure

```text
.
├── include/engine/        # Public API headers (exposed to submodule consumers)
├── src/engine/            # Internal engine implementation (private)
├── tests/                 # Unit test suite using Google Test
├── demos/                 # Runnable demo applications, editor, and runtime
├── docs/                  # Living Engine Documentation Wiki (docs/README.md)
│   ├── specs/             # Feature spec state machine (README.md, TEMPLATE.md)
│   ├── architecture/      # High-level architecture and system design
│   ├── subsystems/        # Deep dives into each engine subsystem
│   ├── guides/            # Submodule consumer and developer guides
│   ├── standards/         # Pointers to canonical skills & REVIEW.md
│   ├── archive/           # Archived milestones and session logs
│   └── adr/               # Architecture Decision Records (ADRs)
├── scripts/
│   └── check_spec_gate.sh # Validates spec APPROVED state & allowed_paths scope
├── .agents/
│   ├── agents/            # 4-agent pipeline (orchestrator, systems, coding, reviewer)
│   └── skills/            # On-demand skills (google-cpp-style, code-optimization, etc.)
├── .github/
│   ├── workflows/ci.yml   # Format, CMake build, CTest, and PR spec gate checks
│   └── PULL_REQUEST_TEMPLATE.md
├── AGENTS.md              # Concise root contract, commands, and routing table
├── REVIEW.md              # Deterministic review severities and engine invariants
├── TASKS.md               # Active roadmap and in-flight feature spec tracker
├── CMakeLists.txt         # Submodule-friendly root CMake build file
└── Makefile               # Ergonomic developer commands
```

---

## Multi-Agent Workflow, Spec State Machine & CI

All non-trivial changes move through an artifact-driven handoff contract in `docs/specs/<feature>.md` ([Specification Guide](docs/specs/README.md)):

1. **`orchestrator`** — Dissects work from `TASKS.md`, defines `allowed_paths` and acceptance criteria in `docs/specs/<feature>.md`, and routes to `NEEDS_DESIGN` (or `READY_FOR_CODE` for internal bug fixes). Finalizes wiki updates (`engine-documentation`) and archiving after `APPROVED`.
2. **`systems`** (`NEEDS_DESIGN` -> `READY_FOR_CODE`) — Owns `include/engine/`, `CMakeLists.txt`, `Makefile`, and `docs/adr/`. Locks public API contracts and ADRs.
3. **`coding`** (`READY_FOR_CODE` / `CHANGES_REQUESTED` -> `READY_FOR_REVIEW`) — Implements `src/engine/`, `tests/`, and `demos/` strictly within `allowed_paths`, passing `make build`, `make test`, and `make format`.
4. **`reviewer`** (`READY_FOR_REVIEW` -> `APPROVED` / `CHANGES_REQUESTED`) — Read-only verifier auditing `git diff` against [`REVIEW.md`](REVIEW.md) and `allowed_paths`.

### Automated CI Checks (`.github/workflows/ci.yml`)
On every push to `main` and pull request, GitHub Actions runs on `ubuntu-latest`:
* `clang-format --dry-run --Werror` across `include/`, `src/`, `tests/`, and `demos/`
* CMake `Release` configuration, parallel build, and `ctest --output-on-failure`
* `./scripts/check_spec_gate.sh` on pull requests containing a `docs/specs/<feature>.md` spec (enforcing `status: APPROVED` and `allowed_paths` compliance)

See **[AGENTS.md](AGENTS.md)** and **[docs/adr/](docs/adr/)** for full governance and architectural history.
