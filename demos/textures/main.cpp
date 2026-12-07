#include "engine/engine.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace {

using engine::input::Input;
using engine::input::KeyCode;
using engine::math::Matrix4;
using engine::math::Vector2;
using engine::renderer::Color;
using engine::renderer::PrimitiveRenderer;
using engine::renderer::RenderQueue;
using engine::renderer::Texture2D;
using engine::renderer::TextureFormat;
using engine::renderer::TextureSpecification;

std::shared_ptr<Texture2D> CreateCheckerboardTexture(std::uint32_t size) {
  TextureSpecification spec;
  spec.width = size;
  spec.height = size;
  spec.format = TextureFormat::RGBA8;
  spec.generate_mips = false;

  std::vector<std::uint32_t> pixels(size * size);
  for (std::uint32_t y = 0; y < size; ++y) {
    for (std::uint32_t x = 0; x < size; ++x) {
      bool is_white = ((x + y) % 2) == 0;
      pixels[y * size + x] = is_white ? 0xFFFFFFFF : 0xFF333333;
    }
  }

  auto tex = Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size() * sizeof(std::uint32_t)));
  return tex;
}

std::shared_ptr<Texture2D> CreateGradientTexture(std::uint32_t size) {
  TextureSpecification spec;
  spec.width = size;
  spec.height = size;
  spec.format = TextureFormat::RGBA8;
  spec.generate_mips = false;

  std::vector<std::uint32_t> pixels(size * size);
  for (std::uint32_t y = 0; y < size; ++y) {
    for (std::uint32_t x = 0; x < size; ++x) {
      auto r = static_cast<std::uint8_t>((x * 255) / (size - 1));
      auto g = static_cast<std::uint8_t>((y * 255) / (size - 1));
      std::uint8_t b = 200;
      std::uint8_t a = 255;
      pixels[y * size + x] = (static_cast<std::uint32_t>(a) << 24) |
                             (static_cast<std::uint32_t>(b) << 16) |
                             (static_cast<std::uint32_t>(g) << 8) | static_cast<std::uint32_t>(r);
    }
  }

  auto tex = Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size() * sizeof(std::uint32_t)));
  return tex;
}

}  // namespace

class TexturesApp : public engine::core::Application {
 public:
  explicit TexturesApp(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    ENGINE_LOG_INFO("================================================");
    ENGINE_LOG_INFO("   Agentic Game Engine - Textures & Z-Sort Demo ");
    ENGINE_LOG_INFO("   Press Esc to Quit                            ");
    ENGINE_LOG_INFO("================================================");

    checker_tex_ = CreateCheckerboardTexture(8);
    gradient_tex_ = CreateGradientTexture(64);
  }

  void OnUpdate(float dt) override {
    angle_ += 0.8f * dt;
  }

  void OnRender(float width, float height) override {
    PrimitiveRenderer::ResetStats();
    auto ortho = Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);

    // Submit out of Z-order to demonstrate RenderQueue Z-sorting:
    // Front-most (z = 2.0) submitted FIRST
    render_queue_.SubmitTexturedQuad(Vector2(420.0f, 210.0f), Vector2(140.0f, 140.0f), checker_tex_,
                                     Color::Cyan(), /*z_index=*/2.0f, angle_);

    // Background (z = 0.0) submitted SECOND
    render_queue_.SubmitTexturedQuad(Vector2(340.0f, 150.0f), Vector2(280.0f, 240.0f),
                                     gradient_tex_, Color::White(), /*z_index=*/0.0f, 0.0f);

    // Middle layer (z = 1.0) submitted LAST
    render_queue_.SubmitQuad(Vector2(390.0f, 190.0f), Vector2(180.0f, 180.0f),
                             Color(0.95f, 0.25f, 0.35f, 0.85f), /*z_index=*/1.0f, -angle_ * 0.5f);

    // Side-by-side tinted checkerboards
    render_queue_.SubmitTexturedQuad(Vector2(80.0f, 190.0f), Vector2(160.0f, 160.0f), checker_tex_,
                                     Color::White(), 0.0f);
    render_queue_.SubmitTexturedQuad(Vector2(720.0f, 190.0f), Vector2(160.0f, 160.0f),
                                     gradient_tex_, Color::Yellow(), 0.0f, -angle_);

    render_queue_.Flush(ortho);
  }

  void OnShutdown() override {
    const auto& stats = PrimitiveRenderer::GetStats();
    ENGINE_LOG_INFO("Batch Stats: " + std::to_string(stats.draw_calls) + " draw call(s), " +
                    std::to_string(stats.quad_count) + " quads");
    ENGINE_LOG_INFO("Textures demo exited cleanly.");
  }

 private:
  std::shared_ptr<Texture2D> checker_tex_;
  std::shared_ptr<Texture2D> gradient_tex_;
  RenderQueue render_queue_;
  float angle_ = 0.0f;
};

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Agentic Game Engine - Textured Quads & RenderQueue";
  config.width = 960;
  config.height = 540;
  config.clear_color = Color(0.09f, 0.11f, 0.15f, 1.0f);
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  TexturesApp app(std::move(config));
  return app.Run();
}
