#include "engine/app/application.h"

#include "engine/assets/asset_manager.h"
#include "engine/audio/audio_engine.h"
#include "engine/core/clock.h"
#include "engine/input/input.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace engine::app {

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

engine::core::SceneManager& Application::EnableSceneManager() {
  if (!owned_scene_manager_) {
    owned_scene_manager_ = std::make_unique<engine::core::SceneManager>();
  }
  active_scene_manager_ = owned_scene_manager_.get();
  return *owned_scene_manager_;
}

void Application::AttachSceneManager(engine::core::SceneManager* manager) {
  owned_scene_manager_.reset();
  active_scene_manager_ = manager;
}

void Application::SetTimeScale(float scale) {
  if (!std::isfinite(scale)) {
    return;
  }
  time_scale_ = std::max(0.0f, scale);
}

ViewportRect Application::ComputeViewportRect(std::uint32_t window_w, std::uint32_t window_h,
                                              std::uint32_t virtual_w, std::uint32_t virtual_h,
                                              ScaleMode mode) {
  if (window_w == 0 || window_h == 0 || mode == ScaleMode::kNone || virtual_w == 0 ||
      virtual_h == 0) {
    return {0u, 0u, window_w, window_h};
  }

  if (mode == ScaleMode::kIntegerScale) {
    const std::uint32_t sx = window_w / virtual_w;
    const std::uint32_t sy = window_h / virtual_h;
    const std::uint32_t scale = std::min(sx, sy);
    if (scale >= 1u) {
      const std::uint32_t vw = virtual_w * scale;
      const std::uint32_t vh = virtual_h * scale;
      return {(window_w - vw) / 2u, (window_h - vh) / 2u, vw, vh};
    }
    // Window smaller than virtual resolution falls back cleanly to kFitAspect.
  }

  const float target_aspect = static_cast<float>(virtual_w) / static_cast<float>(virtual_h);
  const float win_aspect = static_cast<float>(window_w) / static_cast<float>(window_h);
  if (win_aspect >= target_aspect) {
    const std::uint32_t vh = window_h;
    const std::uint32_t vw = std::min(
        window_w,
        std::max<std::uint32_t>(
            1u, static_cast<std::uint32_t>(std::round(static_cast<float>(vh) * target_aspect))));
    return {(window_w - vw) / 2u, 0u, vw, vh};
  }

  const std::uint32_t vw = window_w;
  const std::uint32_t vh =
      std::min(window_h, std::max<std::uint32_t>(1u, static_cast<std::uint32_t>(std::round(
                                                         static_cast<float>(vw) / target_aspect))));
  return {0u, (window_h - vh) / 2u, vw, vh};
}

engine::math::Vector2 Application::GetVirtualMousePosition(bool clamp) const {
  if (!window_) {
    return {0.0f, 0.0f};
  }
  const float win_h = static_cast<float>(window_->GetHeight());
  if (config_.scale_mode == ScaleMode::kNone || config_.virtual_width == 0 ||
      config_.virtual_height == 0) {
    return engine::input::Input::GetMousePositionBottomLeft(win_h);
  }
  return engine::input::Input::RemapMouseToVirtualBottomLeft(
      engine::input::Input::GetMousePosition(), win_h, static_cast<float>(active_viewport_.x),
      static_cast<float>(active_viewport_.y), static_cast<float>(active_viewport_.width),
      static_cast<float>(active_viewport_.height), static_cast<float>(config_.virtual_width),
      static_cast<float>(config_.virtual_height), clamp);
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
  engine::renderer::draw2d::PrimitiveRenderer::Initialize();
  active_viewport_ =
      ComputeViewportRect(window_->GetWidth(), window_->GetHeight(), config_.virtual_width,
                          config_.virtual_height, config_.scale_mode);
  engine::renderer::hal::RenderCommand::SetViewport(
      active_viewport_.x, active_viewport_.y, active_viewport_.width, active_viewport_.height);

  fixed_accumulator_.fixed_dt = config_.fixed_dt;
  fixed_accumulator_.max_frame_dt = config_.max_frame_dt;
  fixed_accumulator_.max_steps_per_frame = config_.max_fixed_steps_per_frame;
  fixed_accumulator_.Reset();

  time_scale_ =
      (std::isfinite(config_.time_scale) && config_.time_scale >= 0.0f) ? config_.time_scale : 1.0f;
  paused_ = config_.start_paused;
  timers_.Clear();

  OnInit();

  engine::core::Clock clock;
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
            active_scene_manager_->FixedUpdate(engine::core::Timestep(step_dt));
          }
          OnFixedUpdate(step_dt);
        },
        &frame_dt);

    timers_.Update(frame_dt);
    if (active_scene_manager_ != nullptr && config_.auto_update_scene_manager) {
      active_scene_manager_->Update(engine::core::Timestep(frame_dt));
    }
    OnUpdate(frame_dt);

    const std::uint32_t win_w = window_->GetWidth();
    const std::uint32_t win_h = window_->GetHeight();
    active_viewport_ = ComputeViewportRect(win_w, win_h, config_.virtual_width,
                                           config_.virtual_height, config_.scale_mode);
    const bool has_virtual = (config_.scale_mode != ScaleMode::kNone && config_.virtual_width > 0 &&
                              config_.virtual_height > 0);
    const bool letterboxed =
        has_virtual && (active_viewport_.x > 0 || active_viewport_.y > 0 ||
                        active_viewport_.width != win_w || active_viewport_.height != win_h);

    if (letterboxed) {
      engine::renderer::hal::RenderCommand::DisableScissor();
      engine::renderer::hal::RenderCommand::SetViewport(0, 0, win_w, win_h);
      engine::renderer::hal::RenderCommand::SetClearColor(config_.letterbox_color);
      engine::renderer::hal::RenderCommand::Clear();
      engine::renderer::hal::RenderCommand::SetViewport(
          active_viewport_.x, active_viewport_.y, active_viewport_.width, active_viewport_.height);
      engine::renderer::hal::RenderCommand::SetScissor(
          active_viewport_.x, active_viewport_.y, active_viewport_.width, active_viewport_.height);
      engine::renderer::hal::RenderCommand::SetClearColor(config_.clear_color);
      engine::renderer::hal::RenderCommand::Clear();
      engine::renderer::hal::RenderCommand::DisableScissor();
    } else {
      engine::renderer::hal::RenderCommand::SetViewport(
          active_viewport_.x, active_viewport_.y, active_viewport_.width, active_viewport_.height);
      engine::renderer::hal::RenderCommand::SetClearColor(config_.clear_color);
      engine::renderer::hal::RenderCommand::Clear();
    }

    const float render_w =
        has_virtual ? static_cast<float>(config_.virtual_width) : static_cast<float>(win_w);
    const float render_h =
        has_virtual ? static_cast<float>(config_.virtual_height) : static_cast<float>(win_h);

    if (active_scene_manager_ != nullptr && config_.auto_update_scene_manager) {
      active_scene_manager_->Render();
    }
    OnRender(render_w, render_h);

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
  engine::renderer::draw2d::PrimitiveRenderer::Shutdown();
  engine::assets::AssetManager::Clear();
  if (config_.enable_audio) {
    engine::audio::AudioEngine::Shutdown();
  }
  window_.reset();
  return 0;
}

}  // namespace engine::app
