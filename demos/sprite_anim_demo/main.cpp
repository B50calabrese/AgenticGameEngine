#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::shared_ptr<engine::renderer::Texture2D> CreateRunningHeroSheet() {
  // 4 frames of 16x16 side-by-side -> 64x16 RGBA8 sprite sheet
  constexpr std::uint32_t kFrameW = 16;
  constexpr std::uint32_t kFrameH = 16;
  constexpr std::uint32_t kFrames = 4;
  constexpr std::uint32_t kWidth = kFrameW * kFrames;
  constexpr std::uint32_t kHeight = kFrameH;

  std::vector<std::uint8_t> pixels(kWidth * kHeight * 4, 0);
  auto set_px = [&](std::uint32_t x, std::uint32_t y, std::uint8_t r, std::uint8_t g,
                    std::uint8_t b, std::uint8_t a) {
    const std::size_t idx = (y * kWidth + x) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
  };
  auto fill_rect = [&](std::uint32_t ox, std::uint32_t x0, std::uint32_t y0, std::uint32_t w,
                       std::uint32_t h, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    for (std::uint32_t y = y0; y < y0 + h; ++y) {
      for (std::uint32_t x = x0; x < x0 + w; ++x) {
        set_px(ox + x, y, r, g, b, 255);
      }
    }
  };

  for (std::uint32_t f = 0; f < kFrames; ++f) {
    const std::uint32_t ox = f * kFrameW;
    const std::uint32_t bob = (f == 1 || f == 3) ? 1 : 0;

    // Red cap
    fill_rect(ox, 4, 12 + bob, 8, 2, 220, 40, 40);
    fill_rect(ox, 5, 14 + bob, 6, 1, 220, 40, 40);
    // Face + eye
    fill_rect(ox, 5, 9 + bob, 6, 3, 245, 200, 155);
    set_px(ox + 9, 10 + bob, 20, 20, 30, 255);
    // Blue overalls torso
    fill_rect(ox, 5, 5 + bob, 6, 4, 45, 110, 220);

    // Arms & legs stride per frame
    if (f == 0) {
      fill_rect(ox, 3, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 11, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 4, 1, 3, 4, 130, 75, 35);
      fill_rect(ox, 9, 2, 3, 3, 130, 75, 35);
    } else if (f == 1 || f == 3) {
      fill_rect(ox, 4, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 10, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 6, 1, 4, 4, 130, 75, 35);
    } else {
      fill_rect(ox, 11, 7 + bob, 3, 2, 220, 40, 40);
      fill_rect(ox, 2, 6 + bob, 3, 2, 220, 40, 40);
      fill_rect(ox, 3, 2, 3, 3, 130, 75, 35);
      fill_rect(ox, 10, 1, 3, 4, 130, 75, 35);
    }
  }

  engine::renderer::TextureSpecification spec;
  spec.width = kWidth;
  spec.height = kHeight;
  spec.format = engine::renderer::TextureFormat::RGBA8;
  spec.generate_mips = false;
  auto tex = engine::renderer::Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size()));
  return tex;
}

}  // namespace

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
    sheet = CreateRunningHeroSheet();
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
