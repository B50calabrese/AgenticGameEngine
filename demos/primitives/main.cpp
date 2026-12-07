#include "engine/engine.h"
#include "engine/renderer/color.h"
#include "engine/renderer/primitive_renderer.h"

#include <cmath>
#include <string>

class PrimitivesApp : public engine::core::Application {
 public:
  explicit PrimitivesApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    ENGINE_LOG_INFO("================================================");
    ENGINE_LOG_INFO("   Agentic Game Engine - Primitives Demo        ");
    ENGINE_LOG_INFO("   Engine Version: " + engine::GetVersionString());
    ENGINE_LOG_INFO("================================================");
    ENGINE_LOG_INFO("Rendering primitives demo running...");
  }

  void OnUpdate(float /*dt*/) override {
    rotation_ += 0.02f;
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::ResetStats();
    auto ortho = engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);
    engine::renderer::PrimitiveRenderer::BeginBatch(ortho);

    // Grid lines / background axes
    engine::renderer::PrimitiveRenderer::DrawLine(
        engine::math::Vector2(0.0f, 270.0f), engine::math::Vector2(960.0f, 270.0f),
        engine::renderer::Color(0.18f, 0.22f, 0.28f, 1.0f), 2.0f);
    engine::renderer::PrimitiveRenderer::DrawLine(
        engine::math::Vector2(480.0f, 0.0f), engine::math::Vector2(480.0f, 540.0f),
        engine::renderer::Color(0.18f, 0.22f, 0.28f, 1.0f), 2.0f);

    // Left Quadrant: Static Quads & Outlines
    engine::renderer::PrimitiveRenderer::DrawQuad(engine::math::Vector2(60.0f, 320.0f),
                                                  engine::math::Vector2(140.0f, 100.0f),
                                                  engine::renderer::Color::Red());
    engine::renderer::PrimitiveRenderer::DrawQuad(engine::math::Vector2(220.0f, 320.0f),
                                                  engine::math::Vector2(140.0f, 100.0f),
                                                  engine::renderer::Color::Green());
    engine::renderer::PrimitiveRenderer::DrawRectOutline(50.0f, 310.0f, 320.0f, 120.0f,
                                                         engine::renderer::Color::Yellow(), 2.0f);

    // Center: Animated Rotated Quad
    engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
        engine::math::Vector2(480.0f, 270.0f), engine::math::Vector2(120.0f, 120.0f), rotation_,
        engine::renderer::Color::Cyan());
    engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
        engine::math::Vector2(480.0f, 270.0f), engine::math::Vector2(80.0f, 80.0f),
        -rotation_ * 1.5f, engine::renderer::Color::Magenta());

    // Right Quadrant: Circles
    engine::renderer::PrimitiveRenderer::DrawCircle(engine::math::Vector2(750.0f, 370.0f), 50.0f,
                                                    engine::renderer::Color::Orange(), 40);
    engine::renderer::PrimitiveRenderer::DrawCircle(engine::math::Vector2(830.0f, 320.0f), 30.0f,
                                                    engine::renderer::Color::Blue(), 32);

    // Bottom Left: Geometric Triangles
    engine::renderer::PrimitiveRenderer::DrawTriangle(
        100.0f, 80.0f, 200.0f, 80.0f, 150.0f, 200.0f,
        engine::renderer::Color(0.9f, 0.4f, 0.1f, 1.0f));
    engine::renderer::PrimitiveRenderer::DrawTriangle(
        220.0f, 80.0f, 320.0f, 80.0f, 270.0f, 200.0f,
        engine::renderer::Color(0.2f, 0.8f, 0.7f, 1.0f));

    // Bottom Right: Starburst Lines
    float center_x = 750.0f;
    float center_y = 140.0f;
    constexpr int kSpokes = 16;
    for (int s = 0; s < kSpokes; ++s) {
      float angle = (static_cast<float>(s) / kSpokes) * 6.2831853f;
      float ex = center_x + std::cos(angle) * 70.0f;
      float ey = center_y + std::sin(angle) * 70.0f;
      engine::renderer::PrimitiveRenderer::DrawLine(
          center_x, center_y, ex, ey, engine::renderer::Color(0.7f, 0.3f, 0.9f, 0.8f), 2.0f);
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    const auto& stats = engine::renderer::PrimitiveRenderer::GetStats();
    ENGINE_LOG_INFO("Batch Stats: " + std::to_string(stats.draw_calls) + " draw call(s), " +
                    std::to_string(stats.quad_count) + " quads, " +
                    std::to_string(stats.triangle_count) + " triangles, " +
                    std::to_string(stats.line_count) + " lines");
    ENGINE_LOG_INFO("Primitives demo exited cleanly.");
  }

 private:
  float rotation_ = 0.0f;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - 2D Rendering Primitives";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.10f, 0.12f, 0.16f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  PrimitivesApp app(std::move(config));
  return app.Run();
}
