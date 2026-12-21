#include "renderer.h"

#include <cmath>

namespace platformer {

void RenderPlatformer(const LevelState& state, float width, float height) {
  const auto ortho = engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(ortho);

  for (const auto& plat : state.platforms) {
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(plat.position, plat.size, plat.color);
    engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
        plat.position.x, plat.position.y, plat.size.x, plat.size.y,
        engine::renderer::draw2d::Color(1.0f, 1.0f, 1.0f, 0.25f), 1.5f);
  }

  for (const auto& coin : state.coins) {
    if (!coin.collected) {
      const float bob = std::sin(state.elapsed * 4.0f + coin.position.x * 0.05f) * 4.0f;
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          engine::math::Vector2(coin.position.x, coin.position.y + bob), coin.radius,
          engine::renderer::draw2d::Color::Yellow(), 20);
    }
  }

  const engine::renderer::draw2d::Color player_color =
      state.won ? engine::renderer::draw2d::Color::Green()
                : engine::renderer::draw2d::Color::Cyan();
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(state.player.position, state.player.size,
                                                        player_color);
  engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
      state.player.position.x, state.player.position.y, state.player.size.x, state.player.size.y,
      engine::renderer::draw2d::Color::White(), 1.5f);

  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}

}  // namespace platformer
