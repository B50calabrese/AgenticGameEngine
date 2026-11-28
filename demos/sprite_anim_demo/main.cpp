#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

std::shared_ptr<engine::renderer::Texture2D> CreateAnimatedSlimeSheet() {
  // 4 frames of 16x16 side-by-side -> 64x16 RGBA8 sprite sheet
  constexpr std::uint32_t kFrameW = 16;
  constexpr std::uint32_t kFrameH = 16;
  constexpr std::uint32_t kFrames = 4;
  constexpr std::uint32_t kWidth = kFrameW * kFrames;
  constexpr std::uint32_t kHeight = kFrameH;

  std::vector<std::uint8_t> pixels(kWidth * kHeight * 4, 0);
  auto set_px = [&](std::uint32_t x, std::uint32_t y, std::uint8_t r,
                    std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const std::size_t idx = (y * kWidth + x) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
  };

  for (std::uint32_t f = 0; f < kFrames; ++f) {
    const std::uint32_t ox = f * kFrameW;
    const std::uint32_t squash = (f == 1 || f == 3) ? 1 : (f == 2 ? 2 : 0);
    for (std::uint32_t y = 2; y < 14 - squash; ++y) {
      for (std::uint32_t x = 2; x < 14; ++x) {
        const bool is_eye = (y == 7) && (x == 5 || x == 10);
        if (is_eye) {
          set_px(ox + x, y, 20, 20, 30, 255);
        } else {
          set_px(ox + x, y, 60, 220, 130, 255);
        }
      }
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
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  auto font = engine::renderer::Font::Load(
      "thirdparty/fonts/Quicksand-Regular.ttf", 22);
  auto sheet = CreateAnimatedSlimeSheet();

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

    engine::renderer::PrimitiveRenderer::BeginBatch(
        static_cast<float>(window->GetWidth()),
        static_cast<float>(window->GetHeight()));

    engine::math::Vector2 uv_min, uv_max;
    anim.GetFrameUVs(&uv_min, &uv_max);
    engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
        {416.0f, 206.0f}, {128.0f, 128.0f}, sheet, uv_min, uv_max, 0.0f,
        engine::renderer::Color::White());

    if (font) {
      font->DrawString("SpriteAnimation Demo (4-frame procedural sheet)",
                       {210.0f, 420.0f}, engine::renderer::Color::White());
      font->DrawString("Frame: " + std::to_string(anim.current_frame),
                       {425.0f, 140.0f}, engine::renderer::Color::Cyan());
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Sprite animation demo completed (" << frame << " frames)."
            << std::endl;
  return 0;
}
