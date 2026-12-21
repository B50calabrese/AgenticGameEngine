#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

namespace {

class LightingDemoApp : public engine::app::Application {
 public:
  explicit LightingDemoApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 16);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("toggle_bloom", {KeyCode::D1});
    Input::BindAction("toggle_vignette", {KeyCode::D2});
    Input::BindAction("toggle_crt", {KeyCode::D3});
    Input::BindAction("toggle_chromatic", {KeyCode::D4});
    Input::BindAction("toggle_fade", {KeyCode::D5});
    Input::BindAction("toggle_lights", {KeyCode::L});

    const std::uint32_t w = GetConfig().width;
    const std::uint32_t h = GetConfig().height;

    light_renderer_.Initialize(w, h);
    light_renderer_.SetAmbientColor(engine::renderer::draw2d::Color(0.10f, 0.11f, 0.18f, 1.0f));

    post_processor_.Initialize(w, h);
    bloom_pass_ =
        post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kBloom, "Bloom");
    vignette_pass_ = post_processor_.AddPass(
        engine::renderer::effects::PostProcessEffect::kVignette, "Vignette");
    crt_pass_ = post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kCrt, "CRT");
    chromatic_pass_ = post_processor_.AddPass(
        engine::renderer::effects::PostProcessEffect::kChromaticAberration, "ChromaticAberration");
    fade_pass_ = post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kScreenFade,
                                         "ScreenFade");

    post_processor_.SetPassEnabled(bloom_pass_, true);
    post_processor_.SetPassEnabled(vignette_pass_, true);
    post_processor_.SetPassEnabled(crt_pass_, false);
    post_processor_.SetPassEnabled(chromatic_pass_, false);
    post_processor_.SetPassEnabled(fade_pass_, false);

    // Player entity with warm torch light
    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "TorchBearer");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(480.0f, 270.0f));
    auto& player_light = registry_.AddComponent<engine::ecs::PointLight2DComponent>(player_);
    player_light.color = engine::renderer::draw2d::Color(1.0f, 0.72f, 0.35f, 1.0f);
    player_light.radius = 240.0f;
    player_light.intensity = 1.25f;
    player_light.falloff = 1.8f;

    // Orbiting cyan crystal light
    crystal_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(crystal_, "CyanCrystal");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        crystal_, engine::math::Vector2(660.0f, 270.0f));
    auto& crystal_light = registry_.AddComponent<engine::ecs::PointLight2DComponent>(crystal_);
    crystal_light.color = engine::renderer::draw2d::Color(0.25f, 0.88f, 1.0f, 1.0f);
    crystal_light.radius = 210.0f;
    crystal_light.intensity = 1.15f;
    crystal_light.falloff = 2.0f;

    // Flickering magenta brazier
    brazier_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(brazier_, "MagentaBrazier");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        brazier_, engine::math::Vector2(240.0f, 320.0f));
    auto& brazier_light = registry_.AddComponent<engine::ecs::PointLight2DComponent>(brazier_);
    brazier_light.color = engine::renderer::draw2d::Color(1.0f, 0.32f, 0.78f, 1.0f);
    brazier_light.radius = 195.0f;
    brazier_light.intensity = 1.10f;
    brazier_light.falloff = 2.2f;

    std::cout << "Lighting & Post-Processing Demo started. Keys: WASD move, 1-5 toggle effects, L "
                 "toggle lights."
              << std::endl;
  }

  void OnUpdate(float dt) override {
    elapsed_ += dt;

    using engine::input::Input;
    using engine::input::KeyCode;

    if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(player_)) {
      const float speed = 220.0f;
      if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left)) {
        tf->position.x -= speed * dt;
      }
      if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) {
        tf->position.x += speed * dt;
      }
      if (Input::IsKeyPressed(KeyCode::W) || Input::IsKeyPressed(KeyCode::Up)) {
        tf->position.y += speed * dt;
      }
      if (Input::IsKeyPressed(KeyCode::S) || Input::IsKeyPressed(KeyCode::Down)) {
        tf->position.y -= speed * dt;
      }
    }

    if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(crystal_)) {
      tf->position.x = 640.0f + std::cos(elapsed_ * 1.4f) * 140.0f;
      tf->position.y = 270.0f + std::sin(elapsed_ * 1.4f) * 110.0f;
    }

    if (auto* bl = registry_.TryGetComponent<engine::ecs::PointLight2DComponent>(brazier_)) {
      bl->intensity = 1.0f + 0.2f * std::sin(elapsed_ * 9.0f);
    }

    if (Input::IsActionJustPressed("toggle_bloom")) {
      post_processor_.SetPassEnabled(bloom_pass_, !post_processor_.IsPassEnabled(bloom_pass_));
    }
    if (Input::IsActionJustPressed("toggle_vignette")) {
      post_processor_.SetPassEnabled(vignette_pass_,
                                     !post_processor_.IsPassEnabled(vignette_pass_));
    }
    if (Input::IsActionJustPressed("toggle_crt")) {
      post_processor_.SetPassEnabled(crt_pass_, !post_processor_.IsPassEnabled(crt_pass_));
    }
    if (Input::IsActionJustPressed("toggle_chromatic")) {
      post_processor_.SetPassEnabled(chromatic_pass_,
                                     !post_processor_.IsPassEnabled(chromatic_pass_));
    }
    if (Input::IsActionJustPressed("toggle_fade")) {
      post_processor_.SetPassEnabled(fade_pass_, !post_processor_.IsPassEnabled(fade_pass_));
    }
    if (Input::IsActionJustPressed("toggle_lights")) {
      lighting_enabled_ = !lighting_enabled_;
    }

    if (auto* crt = post_processor_.GetPass(crt_pass_)) {
      if (crt->material) {
        crt->material->SetFloat("u_Time", elapsed_);
      }
    }
    if (auto* fade = post_processor_.GetPass(fade_pass_)) {
      if (fade->enabled && fade->material) {
        fade->material->SetFloat("u_Progress", 0.5f * (1.0f - std::cos(elapsed_ * 2.5f)));
      }
    }
  }

  void OnRender(float width, float height) override {
    const auto w = static_cast<std::uint32_t>(width);
    const auto h = static_cast<std::uint32_t>(height);
    if (w == 0 || h == 0) {
      return;
    }

    light_renderer_.Resize(w, h);
    post_processor_.Resize(w, h);

    const auto view_proj =
        engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);

    if (lighting_enabled_) {
      engine::ecs::Lighting2DSystem::RenderLightmap(light_renderer_, view_proj, registry_);
    }

    post_processor_.BeginScene();
    engine::renderer::hal::RenderCommand::SetClearColor(
        engine::renderer::draw2d::Color(0.08f, 0.09f, 0.13f, 1.0f));
    engine::renderer::hal::RenderCommand::Clear();

    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);

    // Checkerboard dungeon floor
    const float tile = 48.0f;
    const int cols = static_cast<int>(width / tile) + 1;
    const int rows = static_cast<int>(height / tile) + 1;
    for (int y = 0; y < rows; ++y) {
      for (int x = 0; x < cols; ++x) {
        const bool even = ((x + y) % 2) == 0;
        const engine::renderer::draw2d::Color c =
            even ? engine::renderer::draw2d::Color(0.22f, 0.24f, 0.30f, 1.0f)
                 : engine::renderer::draw2d::Color(0.18f, 0.20f, 0.26f, 1.0f);
        engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(x * tile, y * tile, tile - 1.0f,
                                                              tile - 1.0f, c);
      }
    }

    // Colored stone pillars
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        180.0f, 140.0f, 56.0f, 56.0f, engine::renderer::draw2d::Color(0.65f, 0.45f, 0.35f, 1.0f));
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        440.0f, 380.0f, 64.0f, 64.0f, engine::renderer::draw2d::Color(0.45f, 0.65f, 0.55f, 1.0f));
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        740.0f, 160.0f, 56.0f, 56.0f, engine::renderer::draw2d::Color(0.60f, 0.50f, 0.72f, 1.0f));

    // Light emitters & player marker
    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(player_)) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          tf->position.x - 16.0f, tf->position.y - 16.0f, 32.0f, 32.0f,
          engine::renderer::draw2d::Color(0.95f, 0.85f, 0.45f, 1.0f));
    }
    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(crystal_)) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          tf->position, 12.0f, engine::renderer::draw2d::Color(0.45f, 0.95f, 1.0f, 1.0f), 20);
    }
    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(brazier_)) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          tf->position, 14.0f, engine::renderer::draw2d::Color(1.0f, 0.45f, 0.82f, 1.0f), 20);
    }

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

    if (lighting_enabled_) {
      light_renderer_.CompositeMultiply(width, height);
    }

    post_processor_.EndSceneAndPresent(w, h);

    if (font_ && font_->GetAtlasTexture()) {
      engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height, false);
      font_->DrawString(
          "REND-11 Lighting & Post-Processing | WASD: Move | L: Lights | 1:Bloom 2:Vignette "
          "3:CRT 4:Chromatic 5:Fade",
          {16.0f, height - 28.0f}, engine::renderer::draw2d::Color::White());
      engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
    }
  }

  void OnShutdown() override {
    light_renderer_.Shutdown();
    post_processor_.Shutdown();
    font_.reset();
  }

 private:
  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId crystal_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId brazier_ = engine::ecs::kNullEntity;

  engine::renderer::effects::LightRenderer2D light_renderer_;
  engine::renderer::effects::PostProcessor post_processor_;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;

  std::size_t bloom_pass_ = 0;
  std::size_t vignette_pass_ = 0;
  std::size_t crt_pass_ = 0;
  std::size_t chromatic_pass_ = 0;
  std::size_t fade_pass_ = 0;
  bool lighting_enabled_ = true;
  float elapsed_ = 0.0f;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Agentic Game Engine - 2D Lighting & Post-Processing";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  LightingDemoApp app(std::move(config));
  return app.Run();
}
