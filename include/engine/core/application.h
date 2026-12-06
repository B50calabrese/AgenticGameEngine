#ifndef ENGINE_CORE_APPLICATION_H_
#define ENGINE_CORE_APPLICATION_H_

#include "engine/platform/window.h"
#include "engine/renderer/color.h"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::core {

struct AppConfig {
  std::string title = "Agentic Game Engine";
  std::uint32_t width = 960;
  std::uint32_t height = 540;
  bool vsync = true;
  bool enable_audio = false;
  int max_frames = -1;  // -1 = run until closed
  engine::renderer::Color clear_color{0.08f, 0.10f, 0.14f, 1.0f};
};

/**
 * @brief Lightweight RAII application runner handling window creation,
 * subsystem initialization/shutdown, and the main frame loop.
 */
class Application {
 public:
  explicit Application(AppConfig config);
  virtual ~Application() = default;

  static int ParseMaxFrames(int argc, char** argv);
  int Run();

 protected:
  virtual void OnInit() {}
  virtual void OnUpdate(float dt) {
    (void)dt;
  }
  virtual void OnRender(float width, float height) {
    (void)width;
    (void)height;
  }
  virtual void OnShutdown() {}

  engine::platform::Window* GetWindow() const {
    return window_.get();
  }
  const AppConfig& GetConfig() const {
    return config_;
  }

 private:
  AppConfig config_;
  std::unique_ptr<engine::platform::Window> window_;
};

}  // namespace engine::core

#endif  // ENGINE_CORE_APPLICATION_H_
