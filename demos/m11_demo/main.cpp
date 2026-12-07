#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <string>

class M11DemoApp : public engine::core::Application {
 public:
  explicit M11DemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    // 1. CORE-03: AssetManager ref-counted caching (request font twice to show hit)
    engine::core::AssetManager::Clear();
    const std::string font_path =
        engine::core::AssetManager::ResolvePath("thirdparty/fonts/Quicksand-Regular.ttf");
    font_ = engine::core::AssetManager::GetFont(font_path, 18);
    auto font_cached = engine::core::AssetManager::GetFont(font_path, 18);
    (void)font_cached;

    // 2. INP-02: Input Action Mapping & Gamepad bindings
    engine::input::Input::ClearActions();
    engine::input::Input::BindAction("pulse", {engine::input::KeyCode::Space});
    engine::input::Input::BindActionGamepad("pulse", engine::input::GamepadButton::A);
    engine::input::Input::BindAction("ping", {engine::input::KeyCode::E});
    engine::input::Input::BindActionGamepad("ping", engine::input::GamepadButton::B);
    engine::input::Input::BindAction(
        "boost", {engine::input::KeyCode::LeftShift, engine::input::KeyCode::RightShift});

    // 3. LUA-03: EventBus + Per-Entity Isolated Lua _ENV Scripts
    auto& bus = engine::core::EventBus::Global();
    bus.Clear();

    bus.Subscribe("pulse_triggered", [&](const std::string&) {
      ++pulse_count_;
      pulse_flash_timer_ = 0.35f;
    });
    bus.Subscribe("orbiter_flipped", [&](const std::string&) { ++orbiter_flips_; });
    bus.Subscribe("ping_bouncer", [&](const std::string&) { ++ping_count_; });

    lua_.RegisterEngineBindings();
    lua_.BindRegistry(&registry_);

    orbiter_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(orbiter_, "Orbiter");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        orbiter_, engine::math::Vector2(270.0f, 290.0f));
    registry_.AddComponent<engine::ecs::ScriptComponent>(
        orbiter_, engine::core::AssetManager::ResolvePath("demos/m11_demo/orbiter.lua"));

    bouncer_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(bouncer_, "Bouncer");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        bouncer_, engine::math::Vector2(500.0f, 290.0f));
    registry_.AddComponent<engine::ecs::ScriptComponent>(
        bouncer_, engine::core::AssetManager::ResolvePath("demos/m11_demo/bouncer.lua"));

    // 4. REND-05: Off-Screen Framebuffer (FBO) for Picture-in-Picture preview
    engine::renderer::FramebufferSpecification fbo_spec;
    fbo_spec.width = 320;
    fbo_spec.height = 200;
    pip_fbo_ = engine::renderer::Framebuffer::Create(fbo_spec);
  }

  void OnUpdate(float dt) override {
    if (pulse_flash_timer_ > 0.0f) {
      pulse_flash_timer_ = std::max(0.0f, pulse_flash_timer_ - dt);
    }

    auto& bus = engine::core::EventBus::Global();
    if (engine::input::Input::IsActionJustPressed("pulse")) {
      bus.Emit("pulse_triggered", "space_or_gamepad_a");
    }
    if (engine::input::Input::IsActionJustPressed("ping")) {
      bus.Emit("ping_bouncer", "e_or_gamepad_b");
    }

    // Run both isolated Lua entity scripts (both define on_update!)
    engine::scripting::ScriptSystem::Update(registry_, lua_, dt);
  }

  void OnRender(float width, float height) override {
    // Pass 1: Render scene into off-screen Framebuffer (REND-05)
    if (pip_fbo_ && pip_fbo_->IsComplete()) {
      pip_fbo_->Bind();
      engine::renderer::RenderCommand::SetClearColor(
          engine::renderer::Color(0.05f, 0.07f, 0.12f, 1.0f));
      engine::renderer::RenderCommand::Clear();
      engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
      DrawEntities();
      engine::renderer::PrimitiveRenderer::EndBatch();
      pip_fbo_->Unbind();
    }

    // Pass 2: Render main viewport + Picture-in-Picture FBO preview + HUD
    if (GetWindow() != nullptr) {
      engine::renderer::RenderCommand::SetViewport(0, 0, GetWindow()->GetWidth(),
                                                   GetWindow()->GetHeight());
    }
    engine::renderer::RenderCommand::SetClearColor(GetConfig().clear_color);
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);

    DrawEntities();

    // Draw FBO Picture-in-Picture preview in top-right corner
    if (pip_fbo_ && pip_fbo_->IsComplete()) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          668.0f, 368.0f, 268.0f, 178.0f, engine::renderer::Color(0.35f, 0.85f, 0.95f, 1.0f));
      engine::renderer::PrimitiveRenderer::DrawTexturedQuad(engine::math::Vector2(672.0f, 372.0f),
                                                            engine::math::Vector2(260.0f, 170.0f),
                                                            pip_fbo_->GetColorAttachmentTexture());
    }

    // On-screen interactive test guide & live telemetry
    if (font_) {
      const auto white = engine::renderer::Color::White();
      const auto cyan = engine::renderer::Color(0.3f, 0.9f, 1.0f, 1.0f);
      const auto amber = engine::renderer::Color(1.0f, 0.78f, 0.3f, 1.0f);

      font_->DrawString("Milestone 11: Engine Architecture Foundations Demo", {24.0f, 560.0f},
                        cyan);
      font_->DrawString("[SPACE / Gamepad A] Pulse Action -> EventBus flips Cyan Orbiter",
                        {24.0f, 530.0f}, white);
      font_->DrawString("[E / Gamepad B] Ping Action -> EventBus kicks Orange Bouncer",
                        {24.0f, 505.0f}, white);
      font_->DrawString("[SHIFT] Hold Boost Action -> 2x speed in both Lua _ENVs", {24.0f, 480.0f},
                        white);

      font_->DrawString("FBO Render Target (PiP)", {680.0f, 554.0f}, amber);

      const std::string telemetry = "EventBus -> Pulses: " + std::to_string(pulse_count_) +
                                    " | Lua Flips: " + std::to_string(orbiter_flips_) +
                                    " | Pings: " + std::to_string(ping_count_);
      font_->DrawString(telemetry, {24.0f, 68.0f}, amber);

      const std::string cache_info =
          "AssetManager -> Fonts: " +
          std::to_string(engine::core::AssetManager::GetCachedFontCount()) +
          " | Hits: " + std::to_string(engine::core::AssetManager::GetCacheHits()) +
          " | Misses: " + std::to_string(engine::core::AssetManager::GetCacheMisses()) +
          " | Gamepad0: " + (engine::input::Input::IsGamepadConnected(0) ? "Connected" : "None");
      font_->DrawString(cache_info, {24.0f, 38.0f}, white);
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    engine::core::EventBus::Global().Clear();
    std::cout << "Milestone 11 demo completed (FBO="
              << (pip_fbo_ && pip_fbo_->IsComplete() ? "OK" : "NONE") << ")." << std::endl;
  }

 private:
  void DrawEntities() {
    engine::renderer::PrimitiveRenderer::DrawQuad(
        410.0f, 160.0f, 240.0f, 280.0f, engine::renderer::Color(0.14f, 0.17f, 0.23f, 1.0f));

    if (pulse_flash_timer_ > 0.0f) {
      const float r = 30.0f + (0.35f - pulse_flash_timer_) * 240.0f;
      engine::renderer::PrimitiveRenderer::DrawCircle(
          270.0f, 290.0f, r, engine::renderer::Color(0.2f, 0.9f, 1.0f, pulse_flash_timer_ * 2.0f));
    }

    if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(orbiter_)) {
      engine::renderer::PrimitiveRenderer::DrawCircle(
          tf->position.x, tf->position.y, 24.0f,
          engine::renderer::Color(0.15f, 0.85f, 0.95f, 1.0f));
    }
    if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(bouncer_)) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          tf->position.x, tf->position.y, 36.0f, 36.0f,
          engine::renderer::Color(0.98f, 0.55f, 0.18f, 1.0f));
    }
  }

  std::shared_ptr<engine::renderer::Font> font_;
  engine::ecs::Registry registry_;
  engine::scripting::LuaState lua_;
  engine::ecs::EntityId orbiter_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId bouncer_ = engine::ecs::kNullEntity;
  std::shared_ptr<engine::renderer::Framebuffer> pip_fbo_;
  int pulse_count_ = 0;
  int orbiter_flips_ = 0;
  int ping_count_ = 0;
  float pulse_flash_timer_ = 0.0f;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Milestone 11 Foundations Demo";
  config.width = 960;
  config.height = 600;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.15f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  M11DemoApp app(std::move(config));
  return app.Run();
}
