# Visuals, Audio, Input & Spatial Physics Guide

Practical developer guide covering `Material2D` shaders/hot-reload, `ParticleSystem` bursts/emitters, `Physics2D` spatial queries, `AudioEngine` SFX/music, and `Input` actions + gamepads.

---

## 1. Custom 2D Materials & Shader Hot-Reload (`Material2D`)

`engine::renderer::draw2d::Material2D` ([include/engine/renderer/draw2d/material.h](../../include/engine/renderer/draw2d/material.h)) pairs a GLSL shader with typed uniform overrides (`SetFloat`, `SetFloat2`, `SetColor`, `SetInt`) and integrates seamlessly into `PrimitiveRenderer::SetMaterial()` / `ResetMaterial()`:

* **Built-In Presets (`MaterialPreset`)**:
  * `Default` — standard textured/tinted quad shader
  * `HitFlash` — `u_FlashAmount` `[0..1]`, `u_FlashColor` (`Color`)
  * `Outline` — `u_OutlineColor` (`Color`), `u_OutlineThickness` (`float`)
  * `Grayscale` — `u_Intensity` `[0..1]`
  * `Dissolve` — `u_Threshold` `[0..1]`, `u_EdgeColor` (`Color`)
  * `WaveDistort` — `u_Time` (`float`), `u_Amplitude` (`float`), `u_Frequency` (`float`)
* **Custom Fragment Shaders & Live Hot-Reload**: Call `Material2D::CreateFromFragmentFile(path, name)` to load a `.frag` file using `PrimitiveRenderer`'s vertex layout, and poll `material->ReloadIfModified()` during `OnUpdate(dt)`.

```cpp
// During OnInit():
auto hit_mat = engine::renderer::draw2d::Material2D::CreatePreset(
    engine::renderer::draw2d::MaterialPreset::HitFlash);
hit_mat->SetColor("u_FlashColor", engine::renderer::draw2d::Color::White());
hit_mat->SetFloat("u_FlashAmount", 0.85f);

auto custom_mat = engine::renderer::draw2d::Material2D::CreateFromFragmentFile(
    engine::assets::AssetManager::ResolvePath("shaders/water.frag"), "Water");

// During OnUpdate(dt):
custom_mat->ReloadIfModified();
custom_mat->SetFloat("u_Time", total_time_);

// During OnRender():
engine::renderer::draw2d::PrimitiveRenderer::SetMaterial(hit_mat);
engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(pos, size, sprite_tex);
engine::renderer::draw2d::PrimitiveRenderer::ResetMaterial();  // Flushes and restores default
```

---

## 2. Pooled 2D Particles (`ParticleSystem`)

`engine::ecs::ParticleEmitterComponent` and `ParticleSystem` ([include/engine/ecs/particle_system.h](../../include/engine/ecs/particle_system.h), standalone config in `include/engine/renderer/effects/particle_system.h`) manage pre-allocated particle pools on entities (respecting `WorldTransform2DComponent` when attached to hierarchies):

* Set `config.emit_rate > 0.0f` for continuous emission, or `0.0f` with `EmitBurst(count)` for impacts/explosions.
* Step with `ParticleSystem::Update(registry, dt)` and draw inside an active `PrimitiveRenderer` batch via `ParticleSystem::Render(registry)`.

```cpp
auto fx = registry_.CreateEntity();
registry_.AddComponent<engine::ecs::Transform2DComponent>(fx, {320.0f, 240.0f});
auto& emitter = registry_.AddComponent<engine::ecs::ParticleEmitterComponent>(fx);
emitter.config.max_particles = 128;
emitter.config.emit_rate = 0.0f;  // Burst-only
emitter.config.min_speed = 60.0f;
emitter.config.max_speed = 180.0f;
emitter.config.start_color = engine::renderer::draw2d::Color::Yellow();
emitter.config.end_color = engine::renderer::draw2d::Color(1.0f, 0.2f, 0.05f, 0.0f);
emitter.EmitBurst(32);
```

---

## 3. Spatial Physics Queries & Scene Resets (`Physics2D`)

Beyond `StepPhysics2D(registry, dt)` ([include/engine/physics/physics_2d.h](../../include/engine/physics/physics_2d.h)), `engine::physics` exposes deterministic spatial queries against `BoxCollider2DComponent` entities matching a `uint32_t mask`:

* **`Raycast2D(registry, origin, direction, max_distance, mask = 0xFFFFFFFFu, ignore = kNullEntity)`**: Returns `RaycastHit2D { hit, entity, point, normal, distance }`.
* **`OverlapCircle(registry, center, radius, mask = 0xFFFFFFFFu)`**: Returns matching `std::vector<engine::ecs::EntityId>`.
* **`OverlapBox(registry, min_pt, max_pt, mask = 0xFFFFFFFFu)`**: Returns matching `std::vector<engine::ecs::EntityId>`.
* **`ResetPhysicsContacts(registry)`**: Clears cached contact-pair state when resetting a level without destroying the `Registry`.

```cpp
const auto hit = engine::physics::Raycast2D(
    registry_, player_pos, aim_dir, 400.0f, /*mask=*/0x00000001u, player_entity_);
if (hit.hit) {
  // Spawn sparks at hit.point oriented by hit.normal
}

const auto nearby = engine::physics::OverlapCircle(registry_, blast_center, 96.0f);
for (const auto eid : nearby) {
  registry_.Events().EmitTo(eid, "explosion_hit", "25");
}
```

---

## 4. Pre-Decoded Audio & Null CI Fallback (`AudioEngine`)

`engine::audio::AudioEngine` ([include/engine/audio/audio_engine.h](../../include/engine/audio/audio_engine.h)) wraps `miniaudio` without exposing audio headers publicly:

* Enable automatic startup/shutdown via `AppConfig::enable_audio = true` (or call `AudioEngine::Initialize()` / `Shutdown()` manually).
* **Zero-I/O SFX**: `LoadSound(path)` resolves and pre-decodes the WAV/audio buffer into memory once (or generates a synthetic fallback tone if `path` does not exist) and populates a pooled voice ring. `PlaySfx(handle, volume, pitch)` reuses pooled voices with `volume` clamped to `[0.0f, 2.0f]` and `pitch` clamped to `[0.25f, 4.0f]`.
* **Music & Mixer Controls**: `PlayMusic(path, loop, volume)`, `SetMusicVolume(volume)`, `StopMusic()`, `IsMusicPlaying()`, `SetMasterVolume(volume)`, `GetActiveVoiceCount()`, and `IsUsingNullBackend()`.

```cpp
const auto shoot_sfx = engine::audio::AudioEngine::LoadSound(
    engine::assets::AssetManager::ResolvePath("sfx/shoot.wav"));
engine::audio::AudioEngine::PlaySfx(shoot_sfx, /*volume=*/0.85f, /*pitch=*/1.08f);
engine::audio::AudioEngine::PlayMusic(
    engine::assets::AssetManager::ResolvePath("music/theme.ogg"), /*loop=*/true, /*volume=*/0.4f);
```

---

## 5. Input Actions, Gamepads & Typed Text (`Input`)

`engine::input::Input` ([include/engine/input/input.h](../../include/engine/input/input.h)) provides both raw device polling and edge-triggered action maps (`IsActionPressed`, `IsActionJustPressed`, `IsActionJustReleased`):

* **Keyboard & Gamepad Bindings**: Bind keys via `BindAction("jump", {KeyCode::Space, KeyCode::W})` and controller buttons via `BindActionGamepad("jump", GamepadButton::A, /*gamepad_id=*/0)`.
* **Analog Sticks & Triggers**: Query `IsGamepadConnected(id)`, `IsGamepadButtonPressed(btn, id)`, and `GetGamepadAxis(GamepadAxis::LeftX, id, deadzone = 0.15f)`.
* **Bottom-Left Mouse Coordinates**: Call `Input::GetMousePositionBottomLeft(viewport_height)` before UI hit-testing or `Camera2DSystem::ScreenToWorld()`.
* **Headless Testing**: Override inputs deterministically in tests with `SetSimulatedKeyState(key, true)` and `ClearSimulatedKeyStates()`, or feed UI text widgets with `PushChar(c)` / `ConsumeTypedChars()`.
