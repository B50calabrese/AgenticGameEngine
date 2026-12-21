#ifndef DEMOS_GAMES_ACTION_ADVENTURE_RENDERER_H_
#define DEMOS_GAMES_ACTION_ADVENTURE_RENDERER_H_

#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <memory>

#include "world_state.h"

namespace action_adventure {

struct GameAssets {
  std::shared_ptr<engine::renderer::draw2d::Font> font;
  std::shared_ptr<engine::renderer::hal::Texture2D> hero_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> slime_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> brazier_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> crate_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> arrow_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> relic_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> sword_tex;

  engine::renderer::sprites::SpriteAnimation hero_anim{4, 8.0f};
  engine::renderer::sprites::SpriteAnimation slime_anim{4, 6.0f};
  engine::renderer::sprites::SpriteAnimation brazier_anim{2, 6.0f};

  void Load();
  void UpdateAnimations(float dt);
  void Release();
};

void RenderTitleScreen(const GameAssets& assets, engine::ui::UIContext& ui, WorldState* state);
void RenderWorld(const GameAssets& assets, WorldState& state);
void RenderHud(const GameAssets& assets, WorldState& state, engine::debug::DevConsole& console,
               const engine::debug::StatsOverlay& stats);

}  // namespace action_adventure

#endif  // DEMOS_GAMES_ACTION_ADVENTURE_RENDERER_H_
