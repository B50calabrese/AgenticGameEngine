#include "engine/engine.h"

#include <iostream>
#include <string>

class LuaDemoApp : public engine::core::Application {
 public:
  explicit LuaDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    lua_.RegisterEngineBindings();

    std::string err;
    const char* script = R"(
      engine.log("Lua demo script initialized!")
      t = 0
      function on_render()
        t = t + 0.03
        local offset = math.sin(t) * 120
        engine.draw_quad(180 + offset, 220, 120, 120, 0.2, 0.7, 0.9, 1.0)
        engine.draw_circle(680 - offset, 280, 60, 0.95, 0.4, 0.3, 1.0)
      end
    )";
    if (!lua_.ExecuteString(script, &err)) {
      std::cerr << "Lua error: " << err << std::endl;
      return;
    }
    initialized_ = true;
  }

  void OnRender(float width, float height) override {
    if (!initialized_) {
      return;
    }

    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    std::string err;
    if (!lua_.CallFunction("on_render", &err)) {
      std::cerr << "Lua runtime error: " << err << std::endl;
      initialized_ = false;
    }
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "Lua demo completed." << std::endl;
  }

 private:
  engine::scripting::LuaState lua_;
  bool initialized_ = false;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Lua Scripting Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  LuaDemoApp app(std::move(config));
  return app.Run();
}
