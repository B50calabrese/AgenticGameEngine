# Code & Spec Review Contract (`REVIEW.md`)

Deterministic checklist enforced by the read-only `reviewer` agent and CI on every change to **AgenticGameEngine**.

---

## 1. Severity Levels & Gate Verdict

* **`Blocker`** — Correctness bug, memory/RAII safety violation, public header vendor leakage, `allowed_paths` violation, missing required tests/ADR, or failing build/test/format check. **Blocks approval (`status: CHANGES_REQUESTED`).**
* **`Major`** — Architectural boundary erosion, per-frame heap allocation in hot loops, Google C++ Style violation (missing braces, non-const reference output param, `using namespace` in headers), or incomplete edge-case handling. **Blocks approval (`status: CHANGES_REQUESTED`).**
* **`Nit`** — Non-blocking readability, comment clarity, or minor naming polish. **May be noted alongside `status: APPROVED`.**

---

## 2. Ignored Paths

* `thirdparty/` — Vendored third-party libraries (e.g., GLAD, `stb`) are excluded from style and review audits unless explicitly targeted by a security or build spec.

---

## 3. Mandatory Engine & Workflow Invariants

### A. Spec Scope & State Compliance (`Blocker`)
1. Active feature work has a valid spec in `docs/specs/<feature>.md` with all four canonical sections populated up to the current stage.
2. Every modified or added file outside `docs/specs/` matches `allowed_paths` in the spec's YAML frontmatter (`scripts/check_spec_gate.sh`).
3. No untracked build artifacts, editor scratch files, or `imgui.ini` exist in the working tree.

### B. Submodule Public Header Isolation (`Blocker`)
1. Files under `include/engine/` **never** `#include` or expose types/handles from GLFW (`GLFW/glfw3.h`), OpenGL/GLAD (`glad/glad.h`, `GL/gl.h`), Dear ImGui (`imgui.h`), or private `src/` headers.
2. Header files **never** contain `using namespace` directives.

### C. RAII, Memory Safety & Performance (`Blocker` / `Major`)
1. **Strict RAII (`Blocker`)**: No raw owning pointers or manual `new` / `delete`. OS, GPU (VAO/VBO/FBO/Shader/Texture), audio, and Lua handles are wrapped in RAII types or `std::unique_ptr` / `std::shared_ptr`.
2. **Hot-Loop Discipline (`Major`)**: Zero per-frame heap allocations inside hot `Update()`, `Render()`, or physics loops; components and batches use contiguous memory.

### D. Tests, ADRs & Build Gates (`Blocker`)
1. **Unit Tests**: New subsystems, public APIs, and bug fixes include Google Test coverage in `tests/`.
2. **Architecture Decision Records**: New subsystems, third-party dependencies, or major architectural shifts include an ADR in `docs/adr/` and an entry in `docs/adr/README.md`.
3. **Deterministic Command Gates**:
   * `make build` compiles cleanly without new warnings (`-Wall -Wextra -Wpedantic`).
   * `make test` (`ctest --output-on-failure`) passes 100% of unit tests.
   * `clang-format --dry-run --Werror` passes across `include/`, `src/`, `tests/`, and `demos/`.

### E. Google C++17 Style (`Major`)
1. Naming: `PascalCase` types/methods, `snake_case` locals/params/namespaces/files, `snake_case_` private/protected members, `kPascalCase` constants/enums.
2. Mandatory curly braces `{}` on all control statements (`if`, `else`, `for`, `while`).
3. Mutated output parameters use non-const pointers (`T* out_param`); read-only object inputs use `const T&`.
