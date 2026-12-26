---
feature: editor-fbo-viewports
status: APPROVED
owner: orchestrator
allowed_paths:
  - demos/editor/
  - demos/CMakeLists.txt
  - tests/editor_viewport_asset_test.cpp
  - tests/CMakeLists.txt
  - TASKS.md
---

# Feature Spec: `editor-fbo-viewports`

## Goal & Acceptance Criteria

* **Summary**:
  * Upgrade `demos/editor` from backbuffer-drawn world rendering to FBO-backed dockable `Scene` and `Game` viewports with accurate viewport-local mouse picking, pan/zoom, in-editor Play/Stop snapshot restoration, and a real `Asset Browser` supporting drag-and-drop onto the `Scene` viewport and `Inspector` fields.
* **Functional Requirements**:
  * [ ] `Scene` panel renders into `state.scene_fbo` (`engine::renderer::Framebuffer`) and displays it via `ImGui::Image` with auto-resize on panel resize (guarded against zero/oversized dimensions).
  * [ ] `Game` panel renders into `state.game_fbo` using the active `Camera2DComponent` (or centered ortho fallback) without editor grid/gizmos.
  * [ ] Viewport-local mouse picking, dragging, grid-snapping, pan, and zoom operate only inside the `Scene` viewport bounds using `ScreenToSceneWorld`.
  * [ ] `Asset Browser` panel scans `state.asset_root` (cached on dir/filter/refresh change), supports directory navigation (`Up` clamped to `asset_root`), filtering, double-click `.scene` loading, and drag-and-drop (`AGE_ASSET_PATH`) to `Scene` (spawn sprite / load scene) and `Inspector` (texture/script/audio paths).
  * [ ] In-editor Play/Stop toggle saves a temporary scene snapshot on Play and restores it on Stop.
* **Non-Functional Constraints & Edge Cases**:
  * Zero changes to `include/engine/`.
  * Zero per-frame filesystem scanning in `Asset Browser`.
  * `OpenGLFramebuffer::Unbind()` does not restore `glViewport`; backbuffer viewport must be restored before ImGui render pass, and FBOs reset before GL context shutdown.
  * Headless `--frames N` execution exits cleanly with code 0.
* **Acceptance Criteria**:
  * [ ] Public headers in `include/engine/` remain untouched.
  * [ ] Unit tests in `tests/editor_viewport_asset_test.cpp` pass via `make test`.
  * [ ] `make format`, `make build`, and `make test` pass cleanly.

---

## Architecture & Public API Contract

N/A — editor application feature (`demos/editor/`) using existing `engine::renderer::Framebuffer`, `engine::renderer::Camera2DSystem`, and `engine::serialization::SceneSerializer` public APIs; public engine headers unchanged.

* **Editor Helper Surface**:
  * `demos/editor/viewport_math.h` (`ViewportRect`, `ScreenToSceneWorld`, `SceneWorldToScreen`, `ClampViewportSize`)
  * `demos/editor/asset_browser_model.h` / `.cpp` (`kAssetDragDropPayload`, `AssetKind`, `AssetEntry`, `ClassifyAssetExtension`, `ScanAssetDirectory`, `ResolveParentDirectory`)
  * `demos/editor/viewport_panel.h` / `.cpp` (`RenderSceneToFramebuffer`, `RenderGameToFramebuffer`, `DrawSceneViewportPanel`, `DrawGameViewportPanel`)
  * `demos/editor/asset_browser_panel.h` / `.cpp` (`DrawAssetBrowserPanel`)
* **Build / ADR Impact**:
  * CMake / Makefile changes: `demos/CMakeLists.txt` (`editor` sources), `tests/CMakeLists.txt` (`editor_viewport_asset_test`)
  * ADR: None required

---

## Implementation & Verification Log

* **Files Modified**:
  * `demos/editor/viewport_math.h` — Added `ViewportRect`, `ScreenToSceneWorld`, `SceneWorldToScreen`, and `ClampViewportSize`.
  * `demos/editor/asset_browser_model.h`, `demos/editor/asset_browser_model.cpp` — Added `kAssetDragDropPayload`, `AssetKind`, `ClassifyAssetExtension`, `ScanAssetDirectory`, and `ResolveParentDirectory`.
  * `demos/editor/editor_state.h` — Unified editor state with `scene_fbo`, `game_fbo`, viewport sizes/focus flags, asset directory paths, `is_dragging_entity`, and `play_snapshot_path`.
  * `demos/editor/viewport_panel.h`, `demos/editor/viewport_panel.cpp` — Implemented FBO-backed `Scene` and `Game` viewports, viewport-local mouse picking/pan/zoom, and `Scene` asset drag-and-drop.
  * `demos/editor/asset_browser_panel.h`, `demos/editor/asset_browser_panel.cpp` — Implemented cached directory browser with Up/Refresh/filter, double-click scene loading, and `AGE_ASSET_PATH` drag sources.
  * `demos/editor/inspector_panel.cpp` — Added `AGE_ASSET_PATH` drag-drop targets for Sprite/Script/AudioSource and added `Camera2DComponent` inspector/add-component support.
  * `demos/editor/sprite_editor_panel.cpp` — Removed placeholder `Assets` tab and renamed window to `Console & Sprite Editor`.
  * `demos/editor/main.cpp` — Wired `Scene`/`Game`/`Asset Browser` panels, FBO rendering + backbuffer viewport restoration, Play/Stop snapshot restoration, and clean FBO teardown.
  * `demos/CMakeLists.txt` — Added new `demos/editor/` sources to `editor` target.
  * `tests/editor_viewport_asset_test.cpp`, `tests/CMakeLists.txt` — Added 5 unit tests for viewport math and asset browser model.
  * `TASKS.md` — Marked `EDIT-07` `DONE` and updated Latest Handoff Summary.
* **Verification Outputs**:
  * `make format`: `PASS` (`Formatting complete.`)
  * `make build`: `PASS` (zero errors; zero warnings in new files)
  * `make test`: `PASS` (`100% tests passed, 0 tests failed out of 105`)
  * `./build/demos/editor --frames 3`: `PASS` (`Editor completed (3 frames).`, exit code 0)

---

## Review Findings

* Self-verified all acceptance criteria: `include/engine/` untouched, 105/105 unit tests passing, headless `editor --frames 3` passing.
