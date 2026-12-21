#include "engine/engine.h"

#include <cmath>
#include <string>

namespace {

class DebugConsoleTutorialApp : public engine::app::Application {
 public:
  explicit DebugConsoleTutorialApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    // Build a small scene with a solid wall, trigger zone, and camera.
    const auto wall = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        wall, engine::ecs::Transform2DComponent{{560.0f, 180.0f}});
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        wall, engine::ecs::BoxCollider2DComponent{{60.0f, 180.0f}});

    const auto zone = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        zone, engine::ecs::Transform2DComponent{{260.0f, 200.0f}});
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        zone, engine::ecs::BoxCollider2DComponent{{90.0f, 90.0f}, {0.0f, 0.0f}, true});

    cam_.viewport_width = 960.0f;
    cam_.viewport_height = 540.0f;
    cam_.position = {480.0f, 270.0f};
    cam_.clamp_to_bounds = true;
    cam_.bounds_min = {0.0f, 0.0f};
    cam_.bounds_max = {960.0f, 540.0f};

    // Register a custom runtime DevConsole command.
    console_.RegisterCommand("toggle_debug", "Toggle DebugDraw2D collider overlay",
                             [&](const std::vector<std::string>&) {
                               debug_draw_.Toggle();
                               return debug_draw_.IsEnabled() ? "DebugDraw ON" : "DebugDraw OFF";
                             });
    console_.SetOpen(true);
    console_.Execute("toggle_debug");
    console_.Execute("toggle_debug");
  }

  void OnUpdate(float dt) override {
    elapsed_ += dt;
    stats_.Update(dt);
    console_.Update();
  }

  void OnRender(float width, float height) override {
    using engine::renderer::draw2d::Color;
    using engine::renderer::draw2d::PrimitiveRenderer;

    const auto vp = engine::ecs::Camera2DSystem::GetViewProjection(cam_);

    PrimitiveRenderer::BeginBatch(vp);
    PrimitiveRenderer::DrawQuad(0.0f, 0.0f, width, height, Color(0.08f, 0.10f, 0.14f, 1.0f));
    PrimitiveRenderer::DrawQuad(560.0f, 180.0f, 60.0f, 180.0f, Color(0.45f, 0.48f, 0.55f, 1.0f));
    PrimitiveRenderer::EndBatch();

    // Const-safe debug overlays (zero const_cast).
    const engine::math::Vector2 origin{120.0f, 270.0f};
    const engine::math::Vector2 dir{std::cos(std::sin(elapsed_) * 0.25f),
                                    std::sin(std::sin(elapsed_) * 0.25f)};
    const auto hit = engine::physics::Raycast2D(registry_, origin, dir, 600.0f);

    debug_draw_.DrawColliders(registry_);
    debug_draw_.DrawCameraBounds(cam_);
    debug_draw_.DrawRayHit(origin, dir, 600.0f, hit);
    debug_draw_.Flush(vp);

    stats_.Render(width, height, font_);
    console_.Render(width, height, font_);
  }

  void OnShutdown() override {
    font_.reset();
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::ecs::Registry registry_;
  engine::ecs::Camera2DComponent cam_;
  engine::debug::DebugDraw2D debug_draw_;
  engine::debug::DevConsole console_;
  engine::debug::StatsOverlay stats_;
  float elapsed_ = 0.0f;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "Tutorial 08 - DebugDraw2D & DevConsole";
  cfg.width = 960;
  cfg.height = 540;
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  DebugConsoleTutorialApp app(std::move(cfg));
  return app.Run();
}
