#include "engine/engine.h"

#include <string>

namespace {

class VirtualResUiTutorialApp : public engine::app::Application {
 public:
  explicit VirtualResUiTutorialApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    engine::input::Input::BindAction("cycle_scale", {engine::input::KeyCode::F1});
    engine::input::Input::BindAction("focus_next", {engine::input::KeyCode::Tab});
    engine::input::Input::BindAction("activate", {engine::input::KeyCode::Enter});
  }

  void OnUpdate(float dt) override {
    if (show_pulse_) {
      progress_ += dt * 0.25f * speed_;
      if (progress_ > 1.0f) {
        progress_ -= 1.0f;
      }
    }
    if (engine::input::Input::IsActionJustPressed("focus_next")) {
      ui_.FocusNext();
    }
    if (engine::input::Input::IsActionJustPressed("activate")) {
      ui_.ActivateFocused();
    }
  }

  void OnRender(float width, float height) override {
    using engine::renderer::draw2d::Color;
    using engine::renderer::draw2d::PrimitiveRenderer;
    using engine::ui::Anchor;
    using engine::ui::ComputeAnchoredRect;
    using engine::ui::Rect;

    const Rect screen{0.0f, 0.0f, width, height};

    // World backdrop in fixed virtual coordinates (640x360)
    PrimitiveRenderer::BeginBatch(width, height, false);
    PrimitiveRenderer::DrawQuad(0.0f, 0.0f, width, height, Color(0.09f, 0.12f, 0.18f, 1.0f));
    PrimitiveRenderer::DrawQuad(40.0f, 40.0f, width - 80.0f, height - 80.0f,
                                Color(0.14f, 0.19f, 0.28f, 1.0f));
    PrimitiveRenderer::EndBatch();

    // Virtual-mouse aware immediate-mode UI
    const auto vmouse = GetVirtualMousePosition(true);
    const bool mouse_down =
        engine::input::Input::IsMouseButtonPressed(engine::input::MouseButton::Left);
    ui_.BeginFrame(vmouse, mouse_down);

    const Rect panel = ComputeAnchoredRect(screen, Anchor::Center, {380.0f, 230.0f});
    ui_.Panel(panel, Color(0.10f, 0.13f, 0.20f, 0.94f), Color(0.35f, 0.65f, 0.95f, 1.0f), 2.0f);

    if (font_) {
      ui_.Label("Tutorial 05: Virtual Resolution & UIContext",
                {panel.x + 18.0f, panel.y + panel.height - 28.0f}, font_, Color::White());
    }

    const Rect bar =
        ComputeAnchoredRect(panel, Anchor::TopCenter, {320.0f, 18.0f}, {0.0f, -44.0f}, 0.0f);
    ui_.ProgressBar(bar, progress_);

    const Rect slider =
        ComputeAnchoredRect(panel, Anchor::TopCenter, {320.0f, 26.0f}, {0.0f, -76.0f}, 0.0f);
    ui_.Slider("speed", slider, &speed_, 0.25f, 3.0f, "Speed", font_);

    const Rect toggle =
        ComputeAnchoredRect(panel, Anchor::TopCenter, {320.0f, 26.0f}, {0.0f, -110.0f}, 0.0f);
    ui_.Toggle("pulse", toggle, &show_pulse_, "Animate Bar", font_);

    const Rect input =
        ComputeAnchoredRect(panel, Anchor::TopCenter, {320.0f, 26.0f}, {0.0f, -144.0f}, 0.0f);
    ui_.TextInput("player_name", input, &player_name_, 24, font_);

    const Rect btn =
        ComputeAnchoredRect(panel, Anchor::BottomCenter, {160.0f, 30.0f}, {0.0f, 16.0f}, 0.0f);
    if (ui_.Button("reset_btn", btn, "Reset Progress", font_)) {
      progress_ = 0.0f;
    }

    ui_.EndFrame();
  }

  void OnShutdown() override {
    font_.reset();
  }

 private:
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::ui::UIContext ui_;
  float progress_ = 0.35f;
  float speed_ = 1.0f;
  bool show_pulse_ = true;
  std::string player_name_ = "Hero";
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "Tutorial 05 - Virtual Resolution & UIContext";
  cfg.width = 960;
  cfg.height = 540;
  cfg.virtual_width = 640;
  cfg.virtual_height = 360;
  cfg.scale_mode = engine::app::ScaleMode::kFitAspect;
  cfg.letterbox_color = engine::renderer::draw2d::Color(0.03f, 0.04f, 0.06f, 1.0f);
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  VirtualResUiTutorialApp app(std::move(cfg));
  return app.Run();
}
