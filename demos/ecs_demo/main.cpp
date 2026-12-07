#include "engine/engine.h"

#include <iostream>
#include <string>

struct Transform2D {
  float x = 0.0f;
  float y = 0.0f;
  float size = 16.0f;
};

struct Velocity2D {
  float vx = 0.0f;
  float vy = 0.0f;
};

struct ColorComp {
  engine::renderer::Color color;
};

class EcsDemoApp : public engine::core::Application {
 public:
  explicit EcsDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    for (int i = 0; i < 60; ++i) {
      auto e = registry_.CreateEntity();
      registry_.AddComponent<Transform2D>(e, 40.0f + static_cast<float>((i * 37) % 880),
                                          40.0f + static_cast<float>((i * 53) % 460),
                                          12.0f + static_cast<float>((i % 4) * 6));
      registry_.AddComponent<Velocity2D>(e, (i % 2 == 0 ? 1.0f : -1.0f) * (80.0f + (i % 5) * 30.0f),
                                         (i % 3 == 0 ? 1.0f : -1.0f) * (70.0f + (i % 4) * 25.0f));
      registry_.AddComponent<ColorComp>(
          e, engine::renderer::Color(0.3f + 0.7f * ((i * 17) % 10) / 10.0f,
                                     0.3f + 0.7f * ((i * 31) % 10) / 10.0f,
                                     0.5f + 0.5f * ((i * 13) % 10) / 10.0f, 1.0f));
    }
  }

  void OnUpdate(float dt) override {
    const float w = GetWindow() != nullptr ? static_cast<float>(GetWindow()->GetWidth()) : 960.0f;
    const float h = GetWindow() != nullptr ? static_cast<float>(GetWindow()->GetHeight()) : 540.0f;

    registry_.GetView<Transform2D, Velocity2D>().Each(
        [&](engine::ecs::EntityId, Transform2D& t, Velocity2D& v) {
          t.x += v.vx * dt;
          t.y += v.vy * dt;
          if (t.x < 0.0f || t.x + t.size > w) {
            v.vx = -v.vx;
          }
          if (t.y < 0.0f || t.y + t.size > h) {
            v.vy = -v.vy;
          }
        });
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    registry_.GetView<Transform2D, ColorComp>().Each(
        [](engine::ecs::EntityId, const Transform2D& t, const ColorComp& c) {
          engine::renderer::PrimitiveRenderer::DrawQuad(t.x, t.y, t.size, t.size, c.color);
        });
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "ECS demo completed (" << registry_.AliveCount() << " entities)." << std::endl;
  }

 private:
  engine::ecs::Registry registry_;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - ECS Demo (60 Bouncing Entities)";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  EcsDemoApp app(std::move(config));
  return app.Run();
}
