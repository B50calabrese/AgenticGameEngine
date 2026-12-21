---
name: google-cpp-style
description: Canonical Google C++17 Style Guide rules, naming, formatting, header isolation, and RAII memory ownership standards for engine code.
---

# Google C++ Style Guide for Game Engine Development

This skill is the **single source of truth** for C++17 coding conventions across `include/`, `src/`, `tests/`, and `demos/`.

---

## 1. Naming Conventions

| Entity | Convention | Example |
| :--- | :--- | :--- |
| **Types / Classes / Structs / Enums** | `PascalCase` | `class RenderQueue;`, `struct TransformComponent;` |
| **Functions / Methods** | `PascalCase` | `void Initialize();`, `EntityId CreateEntity();` |
| **Variables / Locals / Parameters** | `snake_case` | `float delta_time = 0.016f;`, `const Vector3& position` |
| **Private / Protected Members** | `snake_case_` (trailing underscore) | `std::vector<EntityId> active_entities_;` |
| **Constants & Enumerators** | `kPascalCase` | `constexpr size_t kMaxBatchQuads = 10000;`, `State::kIdle` |
| **Namespaces** | `snake_case` | `namespace engine::ecs { ... }` |
| **Macros** | `ALL_CAPS` (keep to minimum) | `ENGINE_ASSERT`, `ENGINE_LOG_INFO` |
| **Source / Header Files** | `snake_case` | `batch_renderer.h`, `transform_component.cpp` |
| **Engine Subsystem Directories** | Pure lowercase alphabet (no hyphens/underscores) | `include/engine/renderer/`, `src/engine/ecs/` |

---

## 2. Formatting & Control Flow

1. **Always Use Braces**: Never omit curly braces `{}` on `if`, `else`, `for`, or `while` statements, even for single-line bodies.
2. **Indentation & Width**: 2-space indentation (no tabs), 100-character column limit (enforced by `.clang-format`).
3. **Automated Formatting**: Run `make format` (or `clang-format --dry-run --Werror` in CI) across `include/`, `src/`, `tests/`, and `demos/`.

---

## 3. Function Parameters & Output Semantics

* **Inputs**: Pass cheap primitives (`int`, `float`, `enum`) by value; pass objects by `const T&`.
* **Outputs**: Pass mutated output parameters as non-const pointers (`T* out_value`), never non-const references (`T&`), so mutation is explicit at call sites (`QueryIntersection(ray, &hit)`).

---

## 4. Header Isolation & Namespaces

1. **Include Guards**: Use path-based `#ifndef` / `#define` / `#endif` or `#pragma once`.
2. **Include Order** (enforced by `.clang-format`):
   1. Related engine header (`"engine/..."`)
   2. C/C++ standard library headers (`<cstdint>`, `<memory>`, `<vector>`)
   3. Third-party headers (`<glad/glad.h>`, `<GLFW/glfw3.h>` — **`src/` only, forbidden in `include/engine/`**)
3. **Namespaces**: Encapsulate engine code in `namespace engine` matching sub-package directories (e.g., `engine::renderer::hal`, `engine::renderer::sprites`, `engine::ecs`, `engine::app`). `using namespace` directives in header files are **strictly forbidden**.
4. **Const-Correctness & IWYU**: Zero `const_cast` in engine code (add `const` overloads instead). Explicitly include every header whose symbols are used directly (Include-What-You-Use).
5. **Doxygen Comments**: Public APIs in `include/engine/` must carry `/** ... */` Doxygen comments documenting parameters, return values, and ownership invariants.

---

## 5. Memory Ownership & RAII

* **Strict RAII**: Wrap every OS handle, OpenGL buffer/shader/texture ID, file stream, or Lua state in an RAII type with explicit move semantics and deleted copy operations where unique.
* **Smart vs. Observer Pointers**:
  * Exclusive ownership: `std::unique_ptr<T>`
  * Shared ownership: `std::shared_ptr<T>` (use intentionally; avoid cycles)
  * Non-owning access: raw observer pointer (`T*`) or reference (`const T&`); **never `new` or `delete` raw owning pointers**.
