#include "engine/engine.h"

#include <cmath>
#include <string>
#include <vector>

namespace {

class CompositeAudioTutorialApp : public engine::app::Application {
 public:
  explicit CompositeAudioTutorialApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    using engine::assets::AssetManager;
    using engine::audio::AudioEngine;

    font_ = AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    // Optional asset load: works seamlessly when run from repo root or build dir.
    std::string err;
    const std::string rig_path = AssetManager::ResolvePath(
        "demos/tech/composite_sprites/assets/packed/demo_knight.sockets.json");
    const std::string cat_path =
        AssetManager::ResolvePath("demos/tech/composite_sprites/assets/packed/visual_catalog.json");

    std::uint16_t rig_id = 0;
    if (rigs_.LoadSocketsFile(rig_path, &rig_id, &err) &&
        catalog_.LoadCatalogFile(cat_path, &err)) {
      sprite_.rig_id = rig_id;
      sprite_.facing_idx = 0;
      engine::renderer::sprites::SetAnimationByName(&sprite_, rigs_, "idle", true);
      engine::renderer::sprites::EquipVisualByName(&sprite_, rigs_, catalog_, "body_base");
      has_rig_ = true;
    }

    // Spatial audio setup (safe no-op on headless/null audio backends).
    AudioEngine::SetSfxVolume(0.75f);
    AudioEngine::SetListenerPosition(480.0f, 270.0f);
  }

  void OnUpdate(float dt) override {
    elapsed_ += dt;
    emitter_x_ = 480.0f + std::sin(elapsed_ * 1.4f) * 240.0f;

    // Update listener and compute stereo spatial panning preview.
    engine::audio::AudioEngine::SetListenerPosition(480.0f, 270.0f);
    spatial_ = engine::audio::AudioEngine::ComputeSpatialAudioParams(emitter_x_, 270.0f, 480.0f,
                                                                     270.0f, 420.0f);

    if (has_rig_) {
      engine::renderer::sprites::AdvanceCompositeAnimation(&sprite_, rigs_, dt, &events_);
      events_.clear();
    }
  }

  void OnRender(float width, float height) override {
    using engine::renderer::draw2d::Color;
    using engine::renderer::draw2d::PrimitiveRenderer;

    PrimitiveRenderer::BeginBatch(width, height, false);
    PrimitiveRenderer::DrawQuad(0.0f, 0.0f, width, height, Color(0.08f, 0.10f, 0.15f, 1.0f));

    // Listener marker (center) and moving spatial audio source marker.
    PrimitiveRenderer::DrawCircle(480.0f, 270.0f, 14.0f, Color::Cyan());
    PrimitiveRenderer::DrawCircle(emitter_x_, 270.0f, 12.0f + spatial_.volume_scale * 10.0f,
                                  Color::Orange());

    if (has_rig_) {
      draw_list_.clear();
      engine::renderer::sprites::BuildCompositeDrawList(sprite_, rigs_, catalog_, {480.0f, 180.0f},
                                                        2.0f, 0.5f, &draw_list_);
      engine::renderer::sprites::SubmitCompositeQuads(draw_list_);
    } else {
      // Fallback visual silhouette when packed assets are absent.
      PrimitiveRenderer::DrawQuad(460.0f, 160.0f, 40.0f, 64.0f, Color(0.35f, 0.70f, 0.95f, 1.0f));
      PrimitiveRenderer::DrawQuad(466.0f, 224.0f, 28.0f, 26.0f, Color(0.95f, 0.85f, 0.65f, 1.0f));
    }

    if (font_) {
      font_->DrawString("Tutorial 06: CompositeSprite & Spatial Audio (pan=" +
                            std::to_string(static_cast<int>(spatial_.pan * 100.0f)) + "%)",
                        {24.0f, height - 32.0f}, Color::White());
    }
    PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    font_.reset();
    draw_list_.clear();
    events_.clear();
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::renderer::sprites::RigRegistry rigs_;
  engine::renderer::sprites::VisualCatalog catalog_;
  engine::renderer::sprites::CompositeSprite sprite_;
  std::vector<engine::renderer::sprites::CompositeQuad> draw_list_;
  std::vector<engine::renderer::sprites::CompositeAnimEvent> events_;
  engine::audio::SpatialAudioParams spatial_;
  float elapsed_ = 0.0f;
  float emitter_x_ = 480.0f;
  bool has_rig_ = false;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "Tutorial 06 - CompositeSprite & Spatial Audio";
  cfg.width = 960;
  cfg.height = 540;
  cfg.enable_audio = true;
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  CompositeAudioTutorialApp app(std::move(cfg));
  return app.Run();
}
