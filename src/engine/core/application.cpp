#include "engine/core/application.h"

#include "engine/audio/audio_engine.h"
#include "engine/core/asset_manager.h"
#include "engine/core/clock.h"
#include "engine/input/input.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/renderer/render_command.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace engine::core {

Application::Application(AppConfig config) : config_(std::move(config)) {}

int Application::ParseMaxFrames(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }
  return max_frames;
}

SceneManager& Application::EnableSceneManager() {
  if (!owned_scene_manager_) {
    owned_scene_manager_ = std::make_unique<SceneManager>();
  }
  active_scene_manager_ = owned_scene_manager_.get();
  return *owned_scene_manager_;
}

void Application::AttachSceneManager(SceneManager* manager) {
  owned_scene_manager_.reset();
  active_scene_manager_ = manager;
}

void Application::SetTimeScale(float scale) {
  if (!std::isfinite(scale)) {
    return;
  }
  time_scale_ = std::max(0.0f, scale);
}

int Application::Run() {
  engine::platform::WindowProps props;
  props.title = config_.title;
  props.width = config_.width;
  props.height = config_.height;
  props.vsync = config_.vsync;

  window_ = engine::platform::Window::Create(props);
  if (!window_) {
    std::cerr << "Failed to create window." << std::endl;
    return 1;
  }

  if (config_.enable_audio) {
    engine::audio::AudioEngine::Initialize();
  }
  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window_->GetWidth(), window_->GetHeight());

  fixed_accumulator_.fixed_dt = config_.fixed_dt;
  fixed_accumulator_.max_frame_dt = config_.max_frame_dt;
  fixed_accumulator_.max_steps_per_frame = config_.max_fixed_steps_per_frame;
  fixed_accumulator_.Reset();

  time_scale_ =
      (std::isfinite(config_.time_scale) && config_.time_scale >= 0.0f) ? config_.time_scale : 1.0f;
  paused_ = config_.start_paused;
  timers_.Clear();

  OnInit();

  Clock clock;
  int frame = 0;
  while (!window_->ShouldClose()) {
    if (config_.max_frames >= 0 && frame >= config_.max_frames) {
      break;
    }

    const float raw_dt = clock.Tick().GetSeconds();
    engine::input::Input::Update();

    const float scaled_raw_dt = paused_ ? 0.0f : (raw_dt * time_scale_);
    float frame_dt = 0.0f;
    fixed_accumulator_.Advance(
        scaled_raw_dt,
        [&](float step_dt) {
          if (active_scene_manager_ != nullptr && config_.auto_update_scene_manager) {
            active_scene_manager_->FixedUpdate(Timestep(step_dt));
          }
          OnFixedUpdate(step_dt);
        },
        &frame_dt);

    timers_.Update(frame_dt);
    if (active_scene_manager_ != nullptr && config_.auto_update_scene_manager) {
      active_scene_manager_->Update(Timestep(frame_dt));
    }
    OnUpdate(frame_dt);

    const float w = static_cast<float>(window_->GetWidth());
    const float h = static_cast<float>(window_->GetHeight());
    engine::renderer::RenderCommand::SetViewport(0, 0, window_->GetWidth(), window_->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(config_.clear_color);
    engine::renderer::RenderCommand::Clear();

    if (active_scene_manager_ != nullptr && config_.auto_update_scene_manager) {
      active_scene_manager_->Render();
    }
    OnRender(w, h);

    window_->OnUpdate();
    ++frame;
  }

  OnShutdown();
  timers_.Clear();
  if (owned_scene_manager_ != nullptr) {
    owned_scene_manager_->Shutdown();
    owned_scene_manager_.reset();
  }
  active_scene_manager_ = nullptr;
  engine::renderer::PrimitiveRenderer::Shutdown();
  AssetManager::Clear();
  if (config_.enable_audio) {
    engine::audio::AudioEngine::Shutdown();
  }
  window_.reset();
  return 0;
}

}  // namespace engine::core
