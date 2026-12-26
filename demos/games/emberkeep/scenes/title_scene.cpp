#include "scenes/title_scene.h"

#include "engine/input/input.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/ui/rect.h"

#include "emberkeep_app.h"

namespace emberkeep {

void TitleScene::OnEnter() {
  engine::input::Input::ClearActions();
  engine::input::Input::BindAction("toggle_stats", {engine::input::KeyCode::F3});
  engine::input::Input::BindAction("ui_tab", {engine::input::KeyCode::Tab});
  engine::input::Input::BindAction("ui_confirm", {engine::input::KeyCode::Enter});
  app_->Ui().SetFocusedId("btn_enter");
}

void TitleScene::OnUpdate(engine::core::Timestep) {
  using engine::input::Input;
  using engine::input::KeyCode;
  if (Input::IsActionJustPressed("ui_tab")) {
    if (Input::IsKeyPressed(KeyCode::LeftShift) || Input::IsKeyPressed(KeyCode::RightShift)) {
      app_->Ui().FocusPrev();
    } else {
      app_->Ui().FocusNext();
    }
  }
  if (Input::IsActionJustPressed("ui_confirm")) {
    app_->Ui().ActivateFocused();
  }
}

void TitleScene::OnRender() {
  const float w = app_->ViewportWidth();
  const float h = app_->ViewportHeight();

  engine::renderer::hal::RenderCommand::SetClearColor(
      engine::renderer::draw2d::Color(0.05f, 0.05f, 0.08f, 1.0f));
  engine::renderer::hal::RenderCommand::Clear();

  auto& ui = app_->Ui();
  const auto& assets = app_->Assets();
  auto& prefs = app_->Prefs();

  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(w, h, false);
  ui.BeginFrame(engine::input::Input::GetMousePositionBottomLeft(h));

  const engine::ui::Rect screen{0.0f, 0.0f, w, h};
  const engine::ui::Rect card =
      engine::ui::ComputeAnchoredRect(screen, engine::ui::Anchor::Center, {520.0f, 520.0f});

  if (assets.vfx_ui_tex) {
    ui.NineSlicePanel(card, assets.vfx_ui_tex, {8.0f, 8.0f, 8.0f, 8.0f},
                      engine::renderer::draw2d::Color(0.24f, 0.20f, 0.18f, 0.96f));
  } else {
    ui.Panel(card, engine::renderer::draw2d::Color(0.11f, 0.12f, 0.16f, 0.95f),
             engine::renderer::draw2d::Color(0.85f, 0.58f, 0.22f, 1.0f), 2.0f);
  }

  ui.Label("EMBERKEEP", {card.x + 170.0f, card.y + card.height - 54.0f}, assets.title_font,
           engine::renderer::draw2d::Color(1.0f, 0.78f, 0.34f, 1.0f));
  ui.Label("Lantern-Lit Action Roguelike Showcase", {card.x + 115.0f, card.y + card.height - 84.0f},
           assets.ui_font, engine::renderer::draw2d::Color(0.76f, 0.78f, 0.84f, 1.0f));

  const engine::ui::Rect name_box{card.x + 40.0f, card.y + card.height - 140.0f, 440.0f, 36.0f};
  ui.Label("Keeper Name:", {name_box.x, name_box.y + 42.0f}, assets.ui_font);
  ui.TextInput("input_name", name_box, &prefs.hero_name, 20, assets.ui_font);

  const engine::ui::Rect sl_master{card.x + 40.0f, card.y + card.height - 205.0f, 440.0f, 34.0f};
  const engine::ui::Rect sl_sfx{card.x + 40.0f, card.y + card.height - 255.0f, 440.0f, 34.0f};
  const engine::ui::Rect sl_mus{card.x + 40.0f, card.y + card.height - 305.0f, 440.0f, 34.0f};
  if (ui.Slider("sl_master", sl_master, &prefs.master_volume, 0.0f, 1.0f, "Master Vol",
                assets.ui_font)) {
    app_->ApplyPrefs();
    app_->SavePrefs();
  }
  if (ui.Slider("sl_sfx", sl_sfx, &prefs.sfx_volume, 0.0f, 2.0f, "SFX Vol", assets.ui_font)) {
    app_->ApplyPrefs();
    app_->SavePrefs();
  }
  if (ui.Slider("sl_mus", sl_mus, &prefs.music_volume, 0.0f, 2.0f, "Music Vol", assets.ui_font)) {
    app_->ApplyPrefs();
    app_->SavePrefs();
  }

  const engine::ui::Rect tog_bloom{card.x + 40.0f, card.y + card.height - 355.0f, 210.0f, 32.0f};
  const engine::ui::Rect tog_vig{card.x + 270.0f, card.y + card.height - 355.0f, 210.0f, 32.0f};
  if (ui.Toggle("tog_bloom", tog_bloom, &prefs.enable_bloom, "Bloom", assets.ui_font)) {
    app_->ApplyPrefs();
    app_->SavePrefs();
  }
  if (ui.Toggle("tog_vig", tog_vig, &prefs.enable_vignette, "Vignette", assets.ui_font)) {
    app_->ApplyPrefs();
    app_->SavePrefs();
  }

  const engine::ui::Rect btn_play{card.x + 80.0f, card.y + 72.0f, 360.0f, 44.0f};
  const bool start_run = ui.Button("btn_enter", btn_play, "Descend Into Emberkeep", assets.ui_font);

  ui.Label(
      "Controls: WASD Move | J Sword | K Sunbeam | L Orb | F Nova | Space Dash | Tab Flame | Q "
      "Shield",
      {card.x + 14.0f, card.y + 22.0f}, assets.ui_font,
      engine::renderer::draw2d::Color(0.68f, 0.72f, 0.78f, 1.0f));

  ui.EndFrame();
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

  if (start_run) {
    app_->SavePrefs();
    app_->StartNewRun();
  }
}

}  // namespace emberkeep
