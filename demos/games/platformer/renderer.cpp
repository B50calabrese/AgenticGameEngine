#include "renderer.h"

#include <cmath>

namespace platformer {

void RenderPlatformer(const LevelState& state, float width, float height) {
  const auto ortho = engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);
  engine::renderer::PrimitiveRenderer::BeginBatch(ortho);

  for (const auto& plat : state.platforms) {
    engine::renderer::PrimitiveRenderer::DrawQuad(plat.position, plat.size, plat.color);
    engine::renderer::PrimitiveRenderer::DrawRectOutline(
        plat.position.x, plat.position.y, plat.size.x, plat.size.y,
        engine::renderer::Color(1.0f, 1.0f, 1.0f, 0.25f), 1.5f);
  }

  for (const auto& coin : state.coins) {
    if (!coin.collected) {
      const float bob = std::sin(state.elapsed * 4.0f + coin.position.x * 0.05f) * 4.0f;
      engine::renderer::PrimitiveRenderer::DrawCircle(
          engine::math::Vector2(coin.position.x, coin.position.y + bob), coin.radius,
          engine::renderer::Color::Yellow(), 20);
    }
  }

  const engine::renderer::Color player_color =
      state.won ? engine::renderer::Color::Green() : engine::renderer::Color::Cyan();
  engine::renderer::PrimitiveRenderer::DrawQuad(state.player.position, state.player.size,
                                                player_color);
  engine::renderer::PrimitiveRenderer::DrawRectOutline(
      state.player.position.x, state.player.position.y, state.player.size.x, state.player.size.y,
      engine::renderer::Color::White(), 1.5f);

  engine::renderer::PrimitiveRenderer::EndBatch();
}

}  // namespace platformer
