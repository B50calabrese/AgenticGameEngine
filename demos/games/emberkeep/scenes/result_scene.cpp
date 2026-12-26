#include "scenes/result_scene.h"

#include "engine/input/input.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/ui/rect.h"

#include <sstream>

#include "emberkeep_app.h"

namespace emberkeep {

void ResultScene::OnEnter() {
  engine::input::Input::ClearActions();
  engine::input::Input::BindAction("toggle_stats", {engine::input::KeyCode::F3});
  engine::input::Input::BindAction("ui_tab", {engine::input::KeyCode::Tab});
  engine::input::Input::BindAction("ui_confirm", {engine::input::KeyCode::Enter});
  app_->Ui().SetFocusedId("btn_retry");
}

void ResultScene::OnUpdate(engine::core::Timestep) {
  if (engine::input::Input::IsActionJustPressed("ui_confirm")) {
    app_->Ui().ActivateFocused();
  }
  if (engine::input::Input::IsActionJustPressed("ui_tab")) {
    app_->Ui().FocusNext();
  }
}

void ResultScene::OnRender() {
  const float w = app_->ViewportWidth();
  const float h = app_->ViewportHeight();

  engine::renderer::hal::RenderCommand::SetClearColor(
      engine::renderer::draw2d::Color(0.05f, 0.05f, 0.08f, 1.0f));
  engine::renderer::hal::RenderCommand::Clear();

  auto& ui = app_->Ui();
  const auto& assets = app_->Assets();
  const auto& run = app_->Session();

  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(w, h, false);
  ui.BeginFrame(engine::input::Input::GetMousePositionBottomLeft(h));

  const engine::ui::Rect screen{0.0f, 0.0f, w, h};
  const engine::ui::Rect card =
      engine::ui::ComputeAnchoredRect(screen, engine::ui::Anchor::Center, {460.0f, 340.0f});
  ui.Panel(card, engine::renderer::draw2d::Color(0.11f, 0.11f, 0.15f, 0.96f),
           run.victory ? engine::renderer::draw2d::Color(0.95f, 0.78f, 0.25f, 1.0f)
                       : engine::renderer::draw2d::Color(0.85f, 0.28f, 0.22f, 1.0f),
           2.0f);

  ui.Label(run.victory ? "HOLLOW WARDEN SLAIN!" : "THE LANTERN EXTINGUISHED",
           {card.x + 65.0f, card.y + card.height - 56.0f}, assets.title_font,
           run.victory ? engine::renderer::draw2d::Color(1.0f, 0.85f, 0.35f, 1.0f)
                       : engine::renderer::draw2d::Color(0.95f, 0.36f, 0.28f, 1.0f));

  std::ostringstream summary;
  summary << "Keeper: " << app_->Prefs().hero_name << "   |   Chambers: " << (run.current_room + 1)
          << "/4";
  ui.Label(summary.str(), {card.x + 48.0f, card.y + card.height - 115.0f}, assets.ui_font);

  std::ostringstream stats_line;
  stats_line << "Foes Banished: " << run.enemies_slain
             << "   |   Braziers Lit: " << run.braziers_lit;
  ui.Label(stats_line.str(), {card.x + 48.0f, card.y + card.height - 148.0f}, assets.ui_font);

  const engine::ui::Rect btn_retry{card.x + 48.0f, card.y + 84.0f, 168.0f, 42.0f};
  const engine::ui::Rect btn_title{card.x + 244.0f, card.y + 84.0f, 168.0f, 42.0f};
  const bool retry_run = ui.Button("btn_retry", btn_retry, "Descend Again", assets.ui_font);
  const bool to_title = ui.Button("btn_title", btn_title, "Main Menu", assets.ui_font);

  ui.EndFrame();
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

  if (retry_run) {
    app_->StartNewRun();
  } else if (to_title) {
    app_->SwitchScene("title");
  }
}

}  // namespace emberkeep
