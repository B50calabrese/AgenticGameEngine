# Canonical Frame Loop & Render Pass Ordering

Standard per-frame execution order for **AgenticGameEngine** (`v0.2.0`) applications built on `engine::app::Application`.

---

## 1. Per-Frame Update Order (`Application::Run`)

1. **Poll Window Events & Input Edge Tracking**: `engine::input::Input::Update()` (runs once per rendered frame before gameplay ticks).
2. **Fixed-Timestep Simulation (`OnFixedUpdate(fixed_dt)`)**:
   * `engine::core::SceneManager::FixedUpdate(Timestep(fixed_dt))` (if attached & auto-updated).
   * `engine::physics::StepPhysics2D(registry, fixed_dt)` — deterministic physics, layer/mask filtering, and edge-triggered `collision_*` / `trigger_*` `EntityEvents`.
   * Flush deferred entity destructions via `registry.FlushDestroyed()`.
3. **Variable-Timestep Update (`OnUpdate(dt)`)**:
   * `TimerManager::Update(dt)` (automatic in `Application`).
   * `engine::scripting::ScriptSystem::Update(registry, lua, dt)` (including hot-reload checks).
   * `engine::ecs::AnimationSystem::Update(registry, dt)` and `AdvanceCompositeAnimation(...)`.
   * `engine::ecs::ParticleSystem::Update(registry, dt)`.
   * `engine::ecs::TransformHierarchySystem::Update(registry)` (propagate parent → child `WorldTransform2DComponent`).
   * `engine::ecs::Camera2DSystem::Update(registry, dt)` (after targets move so there is zero 1-frame camera lag).
   * `engine::audio::AudioEngine::SetListenerPosition(cam.position.x, cam.position.y)`.

---

## 2. Canonical Render Pass Ordering (`OnRender(width, height)`)

> **Important**: `LightRenderer2D::RenderLightmap()` binds and unbinds its own offscreen FBO (restoring FBO `0`). Always run it **before** `PostProcessor::BeginScene()` so it does not unbind the post-processor's scene FBO prematurely.

```text
Pass 0 (Offscreen Lightmap)   LightRenderer2D / Lighting2DSystem::RenderLightmap(vp, registry)
                              └─ clears to ambient color, draws additive PointLight2D quads, unbinds FBO

Pass 1 (Begin Scene FBO)      PostProcessor::BeginScene()        [optional — omit if no post-processing]

Pass 2 (World Geometry)       PrimitiveRenderer::BeginBatch(vp)  [or RenderQueue::Begin(vp)]
                              ├─ Tilemap / background layers     (layer 0)
                              ├─ Decals / shadows / water        (layer 10)
                              ├─ Y-sorted sprites & composites   (layer 20)
                              ├─ Additive VFX / ParticleSystem   (layer 30)
                              └─ EndBatch() / RenderQueue::Flush()

Pass 3 (Lightmap Composite)   LightRenderer2D::CompositeMultiply(width, height)  [if lighting enabled]

Pass 4 (World Debug Overlay)  DebugDraw2D::Flush(vp)             [optional — toggleable dev visuals]

Pass 5 (Post-Process Present) PostProcessor::EndSceneAndPresent(width, height)   [if Pass 1 ran]

Pass 6 (Screen-Space HUD)     UIContext::BeginFrame(width, height, virtual_mouse)
                              ├─ Anchor/NineSlice panels, bars, buttons, text inputs
                              ├─ UIContext::EndFrame()
                              ├─ StatsOverlay::Render(...)       [optional]
                              └─ DevConsole::Render(...)         [optional]
```

---

## 3. Virtual Resolution & Mouse Coordinate Rules

* When `AppConfig::scale_mode != ScaleMode::kNone`, `Application::Run()` sets the active letterboxed viewport and scissor automatically before `OnRender(virtual_width, virtual_height)`.
* Always pass `Application::GetVirtualMousePosition()` (or `Input::RemapMouseToVirtualBottomLeft(...)`) to `UIContext::BeginFrame(...)` and `Camera2DSystem::ScreenToWorld(...)` so pointer hit-testing matches the letterboxed viewport.
* Keep `width` and `height` passed to `UIContext::BeginFrame(width, height, mouse)` in **bottom-left origin** logical units matching `OnRender(width, height)`.

---

## 4. Opt-In 2.5D Render Order (`include/engine/render25d.h`)

When rendering a 2.5D viewport with `engine::renderer::render25d`, execute these 3 steps inside `OnRender(width, height)`:

1. **3D World Geometry**: `StaticMesh3D::Draw(camera, aspect, fog, /*cull_back_faces=*/true)` — enables depth test/write and back-face culling, restoring prior GL state on return.
2. **3D Billboards**: `BillboardRenderer::Begin(camera, aspect, fog)` → `DrawBillboard(...)` (opaque/cutout + translucent) → `End()` — draws cutout pass (`depthMask = true`), then back-to-front translucent pass (`depthMask = false`), and restores depth test OFF / depth mask ON / culling OFF / alpha blending.
3. **2D Viewmodel & HUD**: `PrimitiveRenderer::BeginBatch(width, height, false)` → crosshair, weapon/hand viewmodel, `Font::DrawString` HUD → `PrimitiveRenderer::EndBatch()`.

---

## Related Docs

* [API Decision Matrix](api_decision_matrix.md)
* [Renderer Subsystem](../subsystems/renderer.md)
* [Core & App Subsystem](../subsystems/core.md)
