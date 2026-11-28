#include <cstdlib>
#include <iostream>
#include <string>

#include "engine/engine.h"
#include "engine/renderer/font.h"

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - Debug Console & Stats Overlay Demo";
  props.width = 960;
  props.height = 540;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    std::cerr << "Failed to create window." << std::endl;
    return 1;
  }

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  auto font = engine::renderer::Font::Load(
      "thirdparty/fonts/Quicksand-Regular.ttf", 18);

  engine::debug::DevConsole console;
  engine::debug::StatsOverlay stats;
  console.SetOpen(true);
  int quad_count = 3;

  console.RegisterCommand("add_quad", "Add a quad to the scene",
                          [&](const std::vector<std::string>&) {
                            ++quad_count;
                            return "Quads: " + std::to_string(quad_count);
                          });
  console.Execute("help");
  console.Execute("add_quad");

  engine::ui::UIContext ui;
  engine::core::Clock clock;
  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    stats.Update(dt);
    console.Update();

    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(w, h);

    for (int i = 0; i < quad_count; ++i) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          80.0f + static_cast<float>(i * 90), 180.0f, 64.0f, 64.0f,
          engine::renderer::Color::Cyan());
    }

    ui.BeginFrame(h);
    if (ui.Button("toggle_console", {40.0f, 40.0f, 180.0f, 40.0f},
                  "Toggle Console", font)) {
      console.Toggle();
    }
    if (ui.Button("toggle_stats", {240.0f, 40.0f, 180.0f, 40.0f},
                  "Toggle Stats", font)) {
      stats.Toggle();
    }
    if (ui.Button("run_cmd", {440.0f, 40.0f, 180.0f, 40.0f},
                  "Exec: add_quad", font)) {
      console.Execute("add_quad");
    }
    ui.EndFrame();

    console.Render(w, h, font);
    stats.Render(w, h, font);

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Debug demo completed (" << frame << " frames)." << std::endl;
  return 0;
}
