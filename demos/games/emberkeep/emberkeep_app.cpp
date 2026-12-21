#include "emberkeep_app.h"

#include "engine/assets/asset_manager.h"
#include "engine/audio/audio_engine.h"
#include "engine/input/input.h"

#include <filesystem>
#include <iostream>
#include <memory>
#include <utility>

#include "room_builder.h"
#include "scenes/dungeon_scene.h"
#include "scenes/result_scene.h"
#include "scenes/title_scene.h"

namespace emberkeep {

EmberkeepApp::EmberkeepApp(engine::app::AppConfig config, bool headless_smoke)
    : engine::app::Application(std::move(config)) {
  run_state_.headless_smoke = headless_smoke;
}

void EmberkeepApp::OnInit() {
  assets_.Load();
  EnsureSerializedRoomsExist(assets_);
  LoadPrefs();

  const std::uint32_t w = GetConfig().width;
  const std::uint32_t h = GetConfig().height;

  light_renderer_.Initialize(w, h);
  light_renderer_.SetAmbientColor(engine::renderer::draw2d::Color(0.28f, 0.30f, 0.40f, 1.0f));

  post_processor_.Initialize(w, h);
  bloom_pass_ =
      post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kBloom, "Bloom");
  vignette_pass_ =
      post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kVignette, "Vignette");
  if (auto* pass = post_processor_.GetPass(vignette_pass_); pass && pass->material) {
    pass->material->SetFloat("u_Intensity", 0.28f);
    pass->material->SetFloat("u_Smoothness", 0.45f);
  }
  fade_pass_ = post_processor_.AddPass(engine::renderer::effects::PostProcessEffect::kScreenFade,
                                       "ScreenFade");
  post_processor_.SetPassEnabled(fade_pass_, false);

  ApplyPrefs();
  engine::input::Input::BindAction("toggle_stats", {engine::input::KeyCode::F3});

  auto& sm = EnableSceneManager();
  sm.RegisterScene("title", std::make_unique<TitleScene>(this));
  sm.RegisterScene("dungeon", std::make_unique<DungeonScene>(this));
  sm.RegisterScene("result", std::make_unique<ResultScene>(this));

  if (run_state_.headless_smoke) {
    StartNewRun();
  } else {
    sm.SwitchTo("title");
  }

  std::cout << "Emberkeep initialized.\n";
}

void EmberkeepApp::OnUpdate(float dt) {
  stats_.Update(dt);
  if (engine::input::Input::IsActionJustPressed("toggle_stats")) {
    stats_.Toggle();
  }
}

void EmberkeepApp::OnShutdown() {
  if (auto* sm = GetSceneManager()) {
    sm->Shutdown();
  }
  light_renderer_.Shutdown();
  post_processor_.Shutdown();
  assets_.Release();
  std::cout << "Emberkeep shut down cleanly.\n";
}

void EmberkeepApp::ApplyPrefs() {
  engine::audio::AudioEngine::SetMasterVolume(prefs_.master_volume);
  engine::audio::AudioEngine::SetSfxVolume(prefs_.sfx_volume);
  engine::audio::AudioEngine::SetMusicVolume(prefs_.music_volume);
  post_processor_.SetPassEnabled(bloom_pass_, prefs_.enable_bloom);
  post_processor_.SetPassEnabled(vignette_pass_, prefs_.enable_vignette);
  stats_.SetVisible(prefs_.show_stats);
}

void EmberkeepApp::LoadPrefs() {
  const std::filesystem::path sav_path =
      std::filesystem::temp_directory_path() / "emberkeep_prefs.sav";
  engine::serialization::SaveState save;
  if (!save.LoadFromFile(sav_path.string())) {
    return;
  }
  prefs_.hero_name = save.GetString("hero_name", prefs_.hero_name);
  prefs_.master_volume = save.GetFloat("master_vol", prefs_.master_volume);
  prefs_.sfx_volume = save.GetFloat("sfx_vol", prefs_.sfx_volume);
  prefs_.music_volume = save.GetFloat("music_vol", prefs_.music_volume);
  prefs_.enable_bloom = save.GetBool("bloom", prefs_.enable_bloom);
  prefs_.enable_vignette = save.GetBool("vignette", prefs_.enable_vignette);
  prefs_.show_stats = save.GetBool("show_stats", prefs_.show_stats);
}

void EmberkeepApp::SavePrefs() const {
  const std::filesystem::path sav_path =
      std::filesystem::temp_directory_path() / "emberkeep_prefs.sav";
  engine::serialization::SaveState save;
  save.SetString("hero_name", prefs_.hero_name);
  save.SetFloat("master_vol", prefs_.master_volume);
  save.SetFloat("sfx_vol", prefs_.sfx_volume);
  save.SetFloat("music_vol", prefs_.music_volume);
  save.SetBool("bloom", prefs_.enable_bloom);
  save.SetBool("vignette", prefs_.enable_vignette);
  save.SetBool("show_stats", prefs_.show_stats);
  save.SaveToFile(sav_path.string());
}

void EmberkeepApp::StartNewRun() {
  const bool headless = run_state_.headless_smoke;
  run_state_ = RunState{};
  run_state_.headless_smoke = headless;
  SwitchScene("dungeon");
}

void EmberkeepApp::SwitchScene(const std::string& name) {
  if (auto* sm = GetSceneManager()) {
    sm->SwitchTo(name);
  }
}

void EmberkeepApp::RequestQuit() {
  SwitchScene("result");
}

}  // namespace emberkeep
