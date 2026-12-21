#ifndef ENGINE_APP_APPLICATION_H_
#define ENGINE_APP_APPLICATION_H_

#include "engine/core/scene.h"
#include "engine/core/timer.h"
#include "engine/core/timestep.h"
#include "engine/math/vector2.h"
#include "engine/platform/window.h"
#include "engine/renderer/draw2d/color.h"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::app {

enum class ScaleMode {
  kNone = 0,
  kFitAspect,
  kIntegerScale,
};

struct ViewportRect {
  std::uint32_t x = 0;
  std::uint32_t y = 0;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};

struct AppConfig {
  std::string title = "Agentic Game Engine";
  std::uint32_t width = 960;
  std::uint32_t height = 540;
  bool vsync = true;
  bool enable_audio = false;
  int max_frames = -1;  // -1 = run until closed
  engine::renderer::draw2d::Color clear_color{0.08f, 0.10f, 0.14f, 1.0f};
  float fixed_dt = 1.0f / 60.0f;      // <= 0 disables fixed-step updates
  float max_frame_dt = 0.25f;         // Clamp frame dt to prevent spiral-of-death
  int max_fixed_steps_per_frame = 8;  // Cap catch-up steps per frame
  bool auto_update_scene_manager = true;
  float time_scale = 1.0f;
  bool start_paused = false;
  std::uint32_t virtual_width = 0;
  std::uint32_t virtual_height = 0;
  ScaleMode scale_mode = ScaleMode::kNone;
  engine::renderer::draw2d::Color letterbox_color{0.0f, 0.0f, 0.0f, 1.0f};
};

/**
 * @brief Lightweight RAII application runner handling window creation,
 * subsystem initialization/shutdown, deterministic fixed-timestep stepping,
 * and optional SceneManager lifecycle integration.
 */
class Application {
 public:
  explicit Application(AppConfig config);
  virtual ~Application() = default;

  static int ParseMaxFrames(int argc, char** argv);
  static ViewportRect ComputeViewportRect(std::uint32_t window_w, std::uint32_t window_h,
                                          std::uint32_t virtual_w, std::uint32_t virtual_h,
                                          ScaleMode mode);
  int Run();

 protected:
  virtual void OnInit() {}
  virtual void OnFixedUpdate(float fixed_dt) {
    (void)fixed_dt;
  }
  virtual void OnUpdate(float dt) {
    (void)dt;
  }
  virtual void OnRender(float width, float height) {
    (void)width;
    (void)height;
  }
  virtual void OnShutdown() {}

  engine::core::SceneManager& EnableSceneManager();
  void AttachSceneManager(engine::core::SceneManager* manager);

  engine::core::SceneManager* GetSceneManager() const {
    return active_scene_manager_;
  }
  float GetFixedInterpolationAlpha() const {
    return fixed_accumulator_.GetAlpha();
  }

  void SetTimeScale(float scale);
  float GetTimeScale() const {
    return time_scale_;
  }
  void SetPaused(bool paused) {
    paused_ = paused;
  }
  bool IsPaused() const {
    return paused_;
  }
  void TogglePaused() {
    paused_ = !paused_;
  }

  engine::core::TimerManager& GetTimers() {
    return timers_;
  }
  const engine::core::TimerManager& GetTimers() const {
    return timers_;
  }

  ViewportRect GetActiveViewport() const {
    return active_viewport_;
  }
  engine::math::Vector2 GetVirtualMousePosition(bool clamp = true) const;

  engine::platform::Window* GetWindow() const {
    return window_.get();
  }
  const AppConfig& GetConfig() const {
    return config_;
  }

 private:
  AppConfig config_;
  std::unique_ptr<engine::platform::Window> window_;
  engine::core::FixedTimestepAccumulator fixed_accumulator_;
  std::unique_ptr<engine::core::SceneManager> owned_scene_manager_;
  engine::core::SceneManager* active_scene_manager_ = nullptr;
  engine::core::TimerManager timers_;
  float time_scale_ = 1.0f;
  bool paused_ = false;
  ViewportRect active_viewport_;
};

}  // namespace engine::app

#endif  // ENGINE_APP_APPLICATION_H_
