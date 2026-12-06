#include "engine/core/application.h"

#include "engine/audio/audio_engine.h"
#include "engine/core/asset_manager.h"
#include "engine/core/clock.h"
#include "engine/input/input.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/renderer/render_command.h"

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

  OnInit();

  Clock clock;
  int frame = 0;
  while (!window_->ShouldClose()) {
    if (config_.max_frames >= 0 && frame >= config_.max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    engine::input::Input::Update();
    OnUpdate(dt);

    const float w = static_cast<float>(window_->GetWidth());
    const float h = static_cast<float>(window_->GetHeight());
    engine::renderer::RenderCommand::SetViewport(0, 0, window_->GetWidth(), window_->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(config_.clear_color);
    engine::renderer::RenderCommand::Clear();

    OnRender(w, h);

    window_->OnUpdate();
    ++frame;
  }

  OnShutdown();
  engine::renderer::PrimitiveRenderer::Shutdown();
  AssetManager::Clear();
  if (config_.enable_audio) {
    engine::audio::AudioEngine::Shutdown();
  }
  window_.reset();
  return 0;
}

}  // namespace engine::core
