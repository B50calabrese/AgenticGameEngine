---
feature: tier2-2a-presentation-ui
status: APPROVED
owner: orchestrator
allowed_paths:
  - include/engine/core/application.h
  - include/engine/input/input.h
  - include/engine/renderer/font.h
  - include/engine/renderer/render_command.h
  - include/engine/ui/ui_context.h
  - src/engine/core/application.cpp
  - src/engine/input/input.cpp
  - src/engine/renderer/font.cpp
  - src/engine/renderer/render_command.cpp
  - src/engine/ui/ui_context.cpp
  - tests/core_test.cpp
  - tests/font_test.cpp
  - tests/ui_test.cpp
---

# Feature Spec: `tier2-2a-presentation-ui`

## Goal & Acceptance Criteria

* **Summary**:
  * Add virtual resolution scaling (`ScaleMode::kNone`, `kFitAspect`, `kIntegerScale`), letterboxing, and mouse remapping (`Application::ComputeViewportRect`, `Input::RemapMouseToVirtualBottomLeft`); `Font::{MeasureText, WrapText, DrawStringWrapped}` with centered button labels; and scissor clipping (`RenderCommand::{SetScissor, DisableScissor}`, `UIContext::{PushClipRect, PopClipRect}`).
* **Acceptance Criteria**:
  * [x] Zero-config `ScaleMode::kNone` preserves existing raw-window behavior; `kIntegerScale` falls back cleanly to `kFitAspect` when window is smaller than virtual resolution.
  * [x] `UIContext::PushClipRect` / `PopClipRect` / `EndFrame` flush `PrimitiveRenderer` before GL scissor state changes and disable scissor at frame end.
  * [x] `make format`, `make build`, `make test`, headless demo, and `./scripts/check_spec_gate.sh` pass.

---

## Architecture & Public API Contract

* `include/engine/core/application.h`, `include/engine/input/input.h`, `include/engine/renderer/font.h`, `include/engine/renderer/render_command.h`, `include/engine/ui/ui_context.h`.

---

## Implementation & Verification Log

* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: `PASS`
  * `make build`: `PASS`
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 137`)
  * `./build/demos/tech_ui_camera_physics --frames 5`: `PASS` (exit 0)
  * `./scripts/check_spec_gate.sh`: `PASS`

---

## Review Findings

* Approved.
