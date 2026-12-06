#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "../common/demo_assets.h"

namespace {}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - Sprite Animation Demo";
  props.width = 960;
  props.height = 540;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    return 1;
  }

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());

  auto font = engine::renderer::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 22);
  auto sheet = engine::renderer::Texture2D::Create("demos/sprite_anim_demo/hero_run.png");
  if (!sheet || !sheet->IsLoaded()) {
    sheet = demo_assets::CreateRunningHeroSheet();
  }

  engine::renderer::SpriteAnimation anim{4, 6.0f, 0, 0.0f, true};
  engine::core::Clock clock;
  int frame = 0;

  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    anim.Update(dt);

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::BeginBatch(static_cast<float>(window->GetWidth()),
                                                    static_cast<float>(window->GetHeight()));

    engine::math::Vector2 uv_min, uv_max;
    anim.GetFrameUVs(&uv_min, &uv_max);
    const float frame_w = static_cast<float>(sheet->GetWidth()) / 4.0f;
    const float frame_h = static_cast<float>(sheet->GetHeight());
    const float draw_h = 160.0f;
    const float draw_w = draw_h * (frame_w / frame_h);
    engine::renderer::PrimitiveRenderer::DrawTexturedQuad({480.0f - draw_w * 0.5f, 200.0f},
                                                          {draw_w, draw_h}, sheet, uv_min, uv_max,
                                                          0.0f, engine::renderer::Color::White());

    if (font) {
      font->DrawString("SpriteAnimation Demo (4-frame procedural sheet)", {210.0f, 420.0f},
                       engine::renderer::Color::White());
      font->DrawString("Frame: " + std::to_string(anim.current_frame), {425.0f, 140.0f},
                       engine::renderer::Color::Cyan());
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Sprite animation demo completed (" << frame << " frames)." << std::endl;
  return 0;
}
