#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

std::string ResolveAssetPath(const std::string& relative) {
  if (std::filesystem::exists(relative)) {
    return relative;
  }
  const std::string parent = "../../" + relative;
  if (std::filesystem::exists(parent)) {
    return parent;
  }
  return relative;
}

}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - Milestone 11 Foundations Demo";
  props.width = 960;
  props.height = 600;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    std::cerr << "Failed to create window." << std::endl;
    return 1;
  }

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  // 1. CORE-03: AssetManager ref-counted caching (request font twice to show hit)
  engine::core::AssetManager::Clear();
  const std::string font_path =
      ResolveAssetPath("thirdparty/fonts/Quicksand-Regular.ttf");
  auto font = engine::core::AssetManager::GetFont(font_path, 18);
  auto font_cached = engine::core::AssetManager::GetFont(font_path, 18);
  (void)font_cached;

  // 2. INP-02: Input Action Mapping & Gamepad bindings
  engine::input::Input::ClearActions();
  engine::input::Input::BindAction("pulse", {engine::input::KeyCode::Space});
  engine::input::Input::BindActionGamepad("pulse",
                                          engine::input::GamepadButton::A);
  engine::input::Input::BindAction("ping", {engine::input::KeyCode::E});
  engine::input::Input::BindActionGamepad("ping",
                                          engine::input::GamepadButton::B);
  engine::input::Input::BindAction("boost", {engine::input::KeyCode::LeftShift,
                                             engine::input::KeyCode::RightShift});

  // 3. LUA-03: EventBus + Per-Entity Isolated Lua _ENV Scripts
  auto& bus = engine::core::EventBus::Global();
  bus.Clear();

  int pulse_count = 0;
  int orbiter_flips = 0;
  int ping_count = 0;
  float pulse_flash_timer = 0.0f;

  bus.Subscribe("pulse_triggered", [&](const std::string&) {
    ++pulse_count;
    pulse_flash_timer = 0.35f;
  });
  bus.Subscribe("orbiter_flipped", [&](const std::string&) { ++orbiter_flips; });
  bus.Subscribe("ping_bouncer", [&](const std::string&) { ++ping_count; });

  engine::ecs::Registry registry;
  engine::scripting::LuaState lua;
  lua.RegisterEngineBindings();
  lua.BindRegistry(&registry);

  const auto orbiter = registry.CreateEntity();
  registry.AddComponent<engine::ecs::TagComponent>(orbiter, "Orbiter");
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      orbiter, engine::math::Vector2(270.0f, 290.0f));
  registry.AddComponent<engine::ecs::ScriptComponent>(
      orbiter, ResolveAssetPath("demos/m11_demo/orbiter.lua"));

  const auto bouncer = registry.CreateEntity();
  registry.AddComponent<engine::ecs::TagComponent>(bouncer, "Bouncer");
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      bouncer, engine::math::Vector2(500.0f, 290.0f));
  registry.AddComponent<engine::ecs::ScriptComponent>(
      bouncer, ResolveAssetPath("demos/m11_demo/bouncer.lua"));

  // 4. REND-05: Off-Screen Framebuffer (FBO) for Picture-in-Picture preview
  engine::renderer::FramebufferSpecification fbo_spec;
  fbo_spec.width = 320;
  fbo_spec.height = 200;
  auto pip_fbo = engine::renderer::Framebuffer::Create(fbo_spec);

  engine::core::Clock clock;
  int frame = 0;

  auto draw_entities = [&]() {
    // Orbit arena ring & bouncer box
    engine::renderer::PrimitiveRenderer::DrawQuad(
        410.0f, 160.0f, 240.0f, 280.0f,
        engine::renderer::Color(0.14f, 0.17f, 0.23f, 1.0f));

    if (pulse_flash_timer > 0.0f) {
      const float r = 30.0f + (0.35f - pulse_flash_timer) * 240.0f;
      engine::renderer::PrimitiveRenderer::DrawCircle(
          270.0f, 290.0f, r,
          engine::renderer::Color(0.2f, 0.9f, 1.0f, pulse_flash_timer * 2.0f));
    }

    if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(
            orbiter)) {
      engine::renderer::PrimitiveRenderer::DrawCircle(
          tf->position.x, tf->position.y, 24.0f,
          engine::renderer::Color(0.15f, 0.85f, 0.95f, 1.0f));
    }
    if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(
            bouncer)) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          tf->position.x, tf->position.y, 36.0f, 36.0f,
          engine::renderer::Color(0.98f, 0.55f, 0.18f, 1.0f));
    }
  };

  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    if (pulse_flash_timer > 0.0f) {
      pulse_flash_timer = std::max(0.0f, pulse_flash_timer - dt);
    }

    // Update Input Action edge tracking
    engine::input::Input::Update();
    if (engine::input::Input::IsActionJustPressed("pulse")) {
      bus.Emit("pulse_triggered", "space_or_gamepad_a");
    }
    if (engine::input::Input::IsActionJustPressed("ping")) {
      bus.Emit("ping_bouncer", "e_or_gamepad_b");
    }

    // Run both isolated Lua entity scripts (both define on_update!)
    engine::scripting::ScriptSystem::Update(registry, lua, dt);

    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());

    // Pass 1: Render scene into off-screen Framebuffer (REND-05)
    if (pip_fbo && pip_fbo->IsComplete()) {
      pip_fbo->Bind();
      engine::renderer::RenderCommand::SetClearColor(
          engine::renderer::Color(0.05f, 0.07f, 0.12f, 1.0f));
      engine::renderer::RenderCommand::Clear();
      engine::renderer::PrimitiveRenderer::BeginBatch(w, h);
      draw_entities();
      engine::renderer::PrimitiveRenderer::EndBatch();
      pip_fbo->Unbind();
    }

    // Pass 2: Render main viewport + Picture-in-Picture FBO preview + HUD
    engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                                 window->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.10f, 0.15f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(w, h);

    draw_entities();

    // Draw FBO Picture-in-Picture preview in top-right corner
    if (pip_fbo && pip_fbo->IsComplete()) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          668.0f, 368.0f, 268.0f, 178.0f,
          engine::renderer::Color(0.35f, 0.85f, 0.95f, 1.0f));
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
          engine::math::Vector2(672.0f, 372.0f),
          engine::math::Vector2(260.0f, 170.0f),
          pip_fbo->GetColorAttachmentTexture());
    }

    // On-screen interactive test guide & live telemetry
    if (font) {
      const auto white = engine::renderer::Color::White();
      const auto cyan = engine::renderer::Color(0.3f, 0.9f, 1.0f, 1.0f);
      const auto amber = engine::renderer::Color(1.0f, 0.78f, 0.3f, 1.0f);

      font->DrawString("Milestone 11: Engine Architecture Foundations Demo",
                       {24.0f, 560.0f}, cyan);
      font->DrawString(
          "[SPACE / Gamepad A] Pulse Action -> EventBus flips Cyan Orbiter",
          {24.0f, 530.0f}, white);
      font->DrawString(
          "[E / Gamepad B] Ping Action -> EventBus kicks Orange Bouncer",
          {24.0f, 505.0f}, white);
      font->DrawString("[SHIFT] Hold Boost Action -> 2x speed in both Lua _ENVs",
                       {24.0f, 480.0f}, white);

      font->DrawString("FBO Render Target (PiP)", {680.0f, 554.0f}, amber);

      const std::string telemetry =
          "EventBus -> Pulses: " + std::to_string(pulse_count) +
          " | Lua Flips: " + std::to_string(orbiter_flips) +
          " | Pings: " + std::to_string(ping_count);
      font->DrawString(telemetry, {24.0f, 68.0f}, amber);

      const std::string cache_info =
          "AssetManager -> Fonts: " +
          std::to_string(engine::core::AssetManager::GetCachedFontCount()) +
          " | Hits: " +
          std::to_string(engine::core::AssetManager::GetCacheHits()) +
          " | Misses: " +
          std::to_string(engine::core::AssetManager::GetCacheMisses()) +
          " | Gamepad0: " +
          (engine::input::Input::IsGamepadConnected(0) ? "Connected" : "None");
      font->DrawString(cache_info, {24.0f, 38.0f}, white);
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::core::AssetManager::Clear();
  bus.Clear();
  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Milestone 11 demo completed (" << frame << " frames, FBO="
            << (pip_fbo && pip_fbo->IsComplete() ? "OK" : "NONE") << ")."
            << std::endl;
  return 0;
}
