# Downstream Consumer Agent Contract (`AgenticGameEngine` v0.2.0)

Read this file + `AGENT_API.md` first instead of scanning `include/engine/`. Use `python3 <submodule>/scripts/pack_context.py --scope <subsystem>` for task-scoped docs.

## Hard Rules
1. **Read-Only Submodule**: Treat `include/engine/` as read-only. Never `#include` from `src/` or vendor headers (`GLFW/`, `glad/`, `lua.h`, `miniaudio.h`, `stb_*`). Link `engine::engine`.
2. **Canonical 0.2.0 Headers**: Use `engine/engine.h`, module umbrellas (`engine/{core,math,platform,input,audio,assets,ui,serialization,renderer,ecs,physics,scripting,debug,app}.h`), or opt-in `engine/render25d.h`. Do not include `@deprecated-forwarding-header` paths (removed in `0.3.0`; opt-out via `-DENGINE_DISABLE_DEPRECATED_SHIMS=ON`).
3. **Coordinates & UVs**: World space, tilemaps, `UIContext`, and textures (`stbi_set_flip_vertically_on_load(1)`) are **bottom-left Y-up**. Raw window mouse coordinates are top-left Y-down — always convert via `Application::GetVirtualMousePosition()` or `Input::GetMousePositionBottomLeft(h)`.
4. **Render Pass Order**: Run `Lighting2DSystem::RenderLightmap(...)` / `LightRenderer2D::RenderLightmap(...)` **before** `PostProcessor::BeginScene()` (it unbinds to FBO `0`). Pass the active viewport rect to `PostProcessor::EndSceneAndPresent(x, y, w, h)` when using `ScaleMode` letterboxing.
5. **ECS Lifetime Safety**: Never call `Registry::DestroyEntity()` inside `Registry::GetView<...>().Each(...)`. Call `Registry::QueueDestroy()` inside views and `Registry::FlushDestroyed()` outside.
6. **Physics & UI Invariants**: Call `engine::physics::ResetPhysicsContacts(registry)` on scene transitions/resets. Call `UIContext::BeginFrame(GetVirtualMousePosition())` — never raw `Input::GetMousePosition()` or deprecated `BeginFrame(float)`.
7. **Opt-In 2.5D (`engine/render25d.h`)**: Render in 3 steps: (1) `StaticMesh3D::Draw(...)` -> (2) `BillboardRenderer::Begin/DrawBillboard/End()` (restores 2D GL state) -> (3) 2D `PrimitiveRenderer` / `Font` HUD.
8. **Pre-Commit Lint**: Run `python3 <submodule>/tools/age_cli/age_tool.py check-consumer <your_src_dir>`.
