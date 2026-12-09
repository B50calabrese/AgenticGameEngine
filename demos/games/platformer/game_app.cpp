#include "game_app.h"

#include <algorithm>
#include <utility>

#include "physics_controller.h"
#include "renderer.h"

namespace platformer {

PlatformerApp::PlatformerApp(engine::core::AppConfig config)
    : engine::core::Application(std::move(config)) {}

void PlatformerApp::OnInit() {
  ENGINE_LOG_INFO("Platformer Demo — Controls: A/D or Arrows, Space/W to Jump, R to Reset");
  ResetLevel(&state_);
}

void PlatformerApp::OnUpdate(float dt) {
  StepPlatformer(&state_, std::min(dt, 0.05f));
}

void PlatformerApp::OnRender(float width, float height) {
  RenderPlatformer(state_, width, height);
}

void PlatformerApp::OnShutdown() {
  ENGINE_LOG_INFO("Platformer demo exited cleanly.");
}

}  // namespace platformer
