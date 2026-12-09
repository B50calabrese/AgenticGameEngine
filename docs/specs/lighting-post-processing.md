---
feature: lighting-post-processing
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/engine.h
  - include/engine/renderer/
  - src/engine/renderer/
  - CMakeLists.txt
  - Makefile
  - README.md
  - demos/lighting_demo/
  - demos/CMakeLists.txt
  - demos/README.md
  - tests/lighting_postprocess_test.cpp
  - tests/CMakeLists.txt
  - docs/README.md
  - docs/subsystems/renderer.md
  - TASKS.md
---

# Feature Spec: `lighting-post-processing`

## Goal & Acceptance Criteria

* **Summary**:
  * Add 2D multi-light rendering (`LightRenderer2D`, `PointLight2DComponent`, `PointLight2D`) and a ping-pong FBO post-processing pipeline (`PostProcessor`, `PostProcessEffect` presets) built on `Framebuffer`, `Material2D`, and `RenderCommand::SetBlendMode`.
* **Functional Requirements**:
  * [ ] `RenderCommand::SetBlendMode(BlendMode)` supports `kAlpha`, `kAdditive`, `kMultiply`, and `kNone` (safe no-op when uninitialized).
  * [ ] `LightRenderer2D` renders an offscreen lightmap FBO from `PointLight2DComponent` / `PointLight2D` sources with configurable ambient color, radius, intensity, and falloff, and composites multiplicatively over the scene.
  * [ ] CPU lighting helpers (`EvaluateLightAttenuation`, `EvaluateLightingAtPoint`, `CollectLights`) operate cleanly without a GL context.
  * [ ] `PostProcessor` manages an ordered chain of `PostProcessPass` effects (`kVignette`, `kBloom`, `kCrt`, `kChromaticAberration`, `kScreenFade`, `kColorGrade`, plus custom `Material2D` passes) across ping-pong FBOs and presents to the target viewport.
  * [ ] `demos/lighting_demo` showcases interactive 2D point lighting and post-processing toggles with `--frames N` headless support.
* **Non-Functional Constraints & Edge Cases**:
  * Public headers in `include/engine/` must remain free of GLFW/OpenGL/ImGui/Lua headers.
  * Zero per-frame heap allocations in `CollectLights`, `RenderLightmap`, and `PostProcessor::EndSceneAndPresent`.
  * Headless unit tests must safely inspect `PostProcessor` passes, default preset uniforms, and `LightRenderer2D` without an active GL context.
* **Acceptance Criteria**:
  * [ ] Public headers remain free of backend header leakage.
  * [ ] Unit tests in `tests/lighting_postprocess_test.cpp` pass via `make test`.
  * [ ] `make format`, `make build`, `make test`, and `./build/demos/lighting_demo --frames 5` pass cleanly.

---

## Architecture & Public API Contract

* **Subsystem & Header Surface**:
  * `include/engine/renderer/render_command.h` (`BlendMode`, `RenderCommand::SetBlendMode`)
  * `include/engine/renderer/lighting_2d.h` (`PointLight2DComponent`, `PointLight2D`, `EvaluateLightAttenuation`, `EvaluateLightingAtPoint`, `CollectLights`, `LightRenderer2D`)
  * `include/engine/renderer/post_processor.h` (`PostProcessEffect`, `PostProcessPass`, `PostProcessor`)
  * `include/engine/engine.h` (includes `lighting_2d.h` and `post_processor.h`)
* **Build / ADR Impact**:
  * CMake / Makefile changes: `CMakeLists.txt` (`lighting_2d.cpp`, `post_processor.cpp`), `demos/CMakeLists.txt` (`lighting_demo`), `Makefile` (`lighting-demo`), `tests/CMakeLists.txt` (`lighting_postprocess_test`)
  * ADR: None required

---

## Implementation & Verification Log

* **Files Modified**:
  * `include/engine/renderer/render_command.h`, `src/engine/renderer/render_command.cpp` — Added `BlendMode` (`kAlpha`, `kAdditive`, `kMultiply`, `kNone`) and `RenderCommand::SetBlendMode`.
  * `include/engine/renderer/lighting_2d.h`, `src/engine/renderer/lighting_2d.cpp` — Added `PointLight2DComponent`, `PointLight2D`, `EvaluateLightAttenuation`, `EvaluateLightingAtPoint`, `CollectLights`, and `LightRenderer2D`.
  * `include/engine/renderer/post_processor.h`, `src/engine/renderer/post_processor.cpp` — Added `PostProcessEffect` presets (`kVignette`, `kBloom`, `kCrt`, `kChromaticAberration`, `kScreenFade`, `kColorGrade`), `PostProcessPass`, and ping-pong `PostProcessor`.
  * `include/engine/engine.h`, `CMakeLists.txt`, `Makefile` — Exposed headers, added engine sources, and added `make lighting-demo`.
  * `demos/lighting_demo/main.cpp`, `demos/CMakeLists.txt`, `demos/README.md` — Added interactive 2D lighting + post-processing showcase demo (`--frames N` supported).
  * `tests/lighting_postprocess_test.cpp`, `tests/CMakeLists.txt` — Added 5 unit tests covering attenuation, point lighting evaluation, ECS light collection, post-processor passes/defaults, and headless `LightRenderer2D`.
  * `docs/subsystems/renderer.md`, `TASKS.md` — Documented `BlendMode`, `LightRenderer2D`, `PostProcessor`, and marked `REND-11` `DONE`.
* **Verification Outputs**:
  * `make format`: `PASS` (`Formatting complete.`)
  * `make build`: `PASS` (zero errors; zero warnings in new files)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 105`)
  * `./build/demos/lighting_demo --frames 5`: `PASS` (exit code 0, zero shader/uniform warnings)

---

## Review Findings

* Self-verified all acceptance criteria: zero vendor header leakage in `include/engine/`, 105/105 unit tests passing, headless `lighting_demo --frames 5` passing cleanly.
