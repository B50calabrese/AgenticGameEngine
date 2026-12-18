#ifndef DEMOS_GAMES_EMBERKEEP_EMBERKEEP_APP_H_
#define DEMOS_GAMES_EMBERKEEP_EMBERKEEP_APP_H_

#include "engine/core/application.h"
#include "engine/debug/dev_console.h"
#include "engine/debug/stats_overlay.h"
#include "engine/renderer/lighting_2d.h"
#include "engine/renderer/post_processor.h"
#include "engine/serialization/save_state.h"
#include "engine/ui/ui_context.h"

#include "emberkeep_assets.h"
#include "emberkeep_components.h"

namespace emberkeep {

class EmberkeepApp : public engine::core::Application {
 public:
  explicit EmberkeepApp(engine::core::AppConfig config, bool headless_smoke = false);

  EmberkeepAssets& Assets() {
    return assets_;
  }
  const EmberkeepAssets& Assets() const {
    return assets_;
  }

  PlayerPrefs& Prefs() {
    return prefs_;
  }
  const PlayerPrefs& Prefs() const {
    return prefs_;
  }

  RunState& Session() {
    return run_state_;
  }
  const RunState& Session() const {
    return run_state_;
  }

  engine::renderer::LightRenderer2D& Lights() {
    return light_renderer_;
  }
  engine::renderer::PostProcessor& PostFx() {
    return post_processor_;
  }
  std::size_t BloomPass() const {
    return bloom_pass_;
  }
  std::size_t VignettePass() const {
    return vignette_pass_;
  }
  std::size_t FadePass() const {
    return fade_pass_;
  }

  engine::ui::UIContext& Ui() {
    return ui_;
  }
  engine::debug::StatsOverlay& Stats() {
    return stats_;
  }
  engine::debug::DevConsole& Console() {
    return console_;
  }

  void ApplyPrefs();
  void LoadPrefs();
  void SavePrefs() const;
  void StartNewRun();
  void SwitchScene(const std::string& name);
  void RequestQuit();

  float ViewportWidth() const {
    return static_cast<float>(GetWindow() != nullptr ? GetWindow()->GetWidth() : GetConfig().width);
  }
  float ViewportHeight() const {
    return static_cast<float>(GetWindow() != nullptr ? GetWindow()->GetHeight()
                                                     : GetConfig().height);
  }

 protected:
  void OnInit() override;
  void OnUpdate(float dt) override;
  void OnShutdown() override;

 private:
  EmberkeepAssets assets_;
  PlayerPrefs prefs_;
  RunState run_state_;

  engine::renderer::LightRenderer2D light_renderer_;
  engine::renderer::PostProcessor post_processor_;
  std::size_t bloom_pass_ = 0;
  std::size_t vignette_pass_ = 0;
  std::size_t fade_pass_ = 0;

  engine::ui::UIContext ui_;
  engine::debug::StatsOverlay stats_;
  engine::debug::DevConsole console_;
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_EMBERKEEP_APP_H_
