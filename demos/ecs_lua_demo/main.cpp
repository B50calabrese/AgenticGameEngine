#include "engine/engine.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

class EcsLuaDemoApp : public engine::core::Application {
 public:
  explicit EcsLuaDemoApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    const std::string script_path =
        (std::filesystem::temp_directory_path() / "age_ecs_lua_demo.lua").string();
    {
      std::ofstream out(script_path);
      out << "x = 160\n"
          << "y = 220\n"
          << "t = 0\n"
          << "function on_create()\n"
          << "  engine.log('ECS Lua script loaded!')\n"
          << "end\n"
          << "function on_update()\n"
          << "  t = t + dt\n"
          << "  x = 420 + math.sin(t * 2.5) * 200\n"
          << "  engine.draw_quad(x, y, 100, 100, 0.3, 0.85, 0.5, 1.0)\n"
          << "end\n";
    }

    lua_.RegisterEngineBindings();

    auto e = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(e, "LuaActor");
    registry_.AddComponent<engine::ecs::ScriptComponent>(e, script_path);
  }

  void OnUpdate(float dt) override {
    dt_ = dt;
  }

  void OnRender(float width, float height) override {
    engine::renderer::PrimitiveRenderer::BeginBatch(width, height);
    engine::scripting::ScriptSystem::Update(registry_, lua_, dt_);
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    std::cout << "ECS+Lua demo completed." << std::endl;
  }

 private:
  engine::scripting::LuaState lua_;
  engine::ecs::Registry registry_;
  float dt_ = 0.0f;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - ECS + Lua Hot-Reload Demo";
  config.width = 960;
  config.height = 540;
  config.clear_color = engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  EcsLuaDemoApp app(std::move(config));
  return app.Run();
}
