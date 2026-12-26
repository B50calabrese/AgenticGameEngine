#include "renderer.h"

#include "engine/input/input.h"

#include <cmath>
#include <string>
#include <utility>

#include "../../common/demo_assets.h"
#include "components.h"

namespace action_adventure {

void GameAssets::Load() {
  font = engine::renderer::draw2d::Font::Load("thirdparty/fonts/Quicksand-Regular.ttf", 18);
  hero_tex = engine::renderer::hal::Texture2D::Create("demos/assets/hero_run.png");
  slime_tex = engine::renderer::hal::Texture2D::Create("demos/assets/enemy_run.png");
  if (!slime_tex || !slime_tex->IsLoaded()) {
    slime_tex = demo_assets::CreateSlimeSheet();
  }
  brazier_tex = demo_assets::CreateBrazierSheet();
  crate_tex = demo_assets::CreateCrateTex();
  arrow_tex = demo_assets::CreateArrowTex();
  relic_tex = demo_assets::CreateRelicTex();
  sword_tex = demo_assets::CreateSwordTex();
}

void GameAssets::UpdateAnimations(float dt) {
  hero_anim.Update(dt);
  slime_anim.Update(dt);
  brazier_anim.Update(dt);
}

void GameAssets::Release() {
  font.reset();
  hero_tex.reset();
  slime_tex.reset();
  brazier_tex.reset();
  crate_tex.reset();
  arrow_tex.reset();
  relic_tex.reset();
  sword_tex.reset();
}

void RenderTitleScreen(const GameAssets& assets, engine::ui::UIContext& ui, WorldState* state) {
  engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(kScreenW, kScreenH);
  ui.BeginFrame(engine::input::Input::GetMousePositionBottomLeft(kScreenH));

  ui.Panel({220.0f, 110.0f, 520.0f, 340.0f},
           engine::renderer::draw2d::Color(0.11f, 0.13f, 0.19f, 0.95f),
           engine::renderer::draw2d::Color(0.45f, 0.60f, 0.85f, 1.0f), 2.5f);

  if (assets.hero_tex && assets.hero_tex->IsLoaded()) {
    engine::math::Vector2 uv0;
    engine::math::Vector2 uv1;
    assets.hero_anim.GetFrameUVs(&uv0, &uv1);
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad({448.0f, 275.0f}, {64.0f, 110.0f},
                                                                  assets.hero_tex, uv0, uv1);
  }

  if (assets.font) {
    assets.font->DrawString("RUINS OF AETHEL", {395.0f, 405.0f},
                            engine::renderer::draw2d::Color::Yellow());
    assets.font->DrawString("5-Room Action Adventure (ECS + Fire)", {320.0f, 235.0f},
                            engine::renderer::draw2d::Color::Cyan());
  }

  if (ui.Button("play", {360.0f, 145.0f, 240.0f, 50.0f}, "PLAY GAME", assets.font)) {
    if (state) {
      state->on_title = false;
    }
  }

  ui.EndFrame();
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}

void RenderWorld(const GameAssets& assets, WorldState& state) {
  const auto view_proj = engine::math::Matrix4::Orthographic(
      state.cam_x, state.cam_x + kScreenW, state.cam_y, state.cam_y + kScreenH, -1.0f, 1.0f);
  engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);

  constexpr int kRoomCoords[5][2] = {{1, 1}, {1, 2}, {1, 0}, {0, 1}, {2, 1}};
  for (int r = 0; r < 5; ++r) {
    const float rx = static_cast<float>(kRoomCoords[r][0]) * kScreenW;
    const float ry = static_cast<float>(kRoomCoords[r][1]) * kScreenH;
    const float shade = 0.08f + (r % 2) * 0.03f;
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        rx + 8.0f, ry + 8.0f, kScreenW - 16.0f, kScreenH - 16.0f,
        engine::renderer::draw2d::Color(shade, shade + 0.02f, shade + 0.05f, 1.0f));
  }

  engine::math::Vector2 b_uv0;
  engine::math::Vector2 b_uv1;
  assets.brazier_anim.GetFrameUVs(&b_uv0, &b_uv1);
  state.registry.GetView<engine::ecs::Transform2DComponent, FireSourceComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
          const FireSourceComp&) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            {tf.position.x - 20.0f, tf.position.y - 20.0f}, {40.0f, 40.0f}, assets.brazier_tex,
            b_uv0, b_uv1);
      });

  state.registry.GetView<engine::ecs::Transform2DComponent, CrateComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf, const CrateComp&) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            {tf.position.x - 16.0f, tf.position.y - 16.0f}, {32.0f, 32.0f}, assets.crate_tex);
      });

  engine::math::Vector2 s_uv0;
  engine::math::Vector2 s_uv1;
  assets.slime_anim.GetFrameUVs(&s_uv0, &s_uv1);
  state.registry.GetView<engine::ecs::Transform2DComponent, HealthComp, EnemyComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf, const HealthComp& hp,
          const EnemyComp&) {
        const auto col = hp.hit_flash > 0.0f ? engine::renderer::draw2d::Color::Yellow()
                                             : engine::renderer::draw2d::Color::White();
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            {tf.position.x - 18.0f, tf.position.y - 18.0f}, {36.0f, 36.0f}, assets.slime_tex, s_uv0,
            s_uv1, 0.0f, col);
      });

  state.registry.GetView<engine::ecs::Transform2DComponent, VelocityComp, ProjectileComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
          const VelocityComp& vel, const ProjectileComp&) {
        const float angle = std::atan2(vel.vy, vel.vx);
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            {tf.position.x - 10.0f, tf.position.y - 5.0f}, {20.0f, 10.0f}, assets.arrow_tex,
            {0.0f, 0.0f}, {1.0f, 1.0f}, angle);
      });

  state.registry.GetView<engine::ecs::Transform2DComponent, OnFireComp>().Each(
      [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf, const OnFireComp&) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
            {tf.position.x - 12.0f, tf.position.y + 4.0f}, {24.0f, 24.0f}, assets.brazier_tex,
            b_uv0, b_uv1);
      });

  if (state.registry.IsAlive(state.relic)) {
    const auto& rtf = state.registry.GetComponent<engine::ecs::Transform2DComponent>(state.relic);
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
        {rtf.position.x - 18.0f, rtf.position.y - 18.0f}, {36.0f, 36.0f}, assets.relic_tex);
  }

  const auto& p_tf = state.registry.GetComponent<engine::ecs::Transform2DComponent>(state.player);
  if (assets.hero_tex && assets.hero_tex->IsLoaded()) {
    engine::math::Vector2 h_uv0;
    engine::math::Vector2 h_uv1;
    assets.hero_anim.GetFrameUVs(&h_uv0, &h_uv1);
    if (state.facing_x < -0.1f) {
      std::swap(h_uv0.x, h_uv1.x);
    }
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
        {p_tf.position.x - 14.0f, p_tf.position.y - 24.0f}, {28.0f, 48.0f}, assets.hero_tex, h_uv0,
        h_uv1);
  } else {
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(p_tf.position.x - 14.0f,
                                                          p_tf.position.y - 14.0f, 28.0f, 28.0f,
                                                          engine::renderer::draw2d::Color::Green());
  }

  if (state.slash_timer > 0.0f) {
    const float sword_angle = std::atan2(state.facing_y, state.facing_x) - 1.5708f;
    engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
        {p_tf.position.x + state.facing_x * 28.0f - 10.0f,
         p_tf.position.y + state.facing_y * 28.0f - 22.0f},
        {20.0f, 44.0f}, assets.sword_tex, {0.0f, 0.0f}, {1.0f, 1.0f}, sword_angle);
  }

  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}

void RenderHud(const GameAssets& assets, WorldState& state, engine::debug::DevConsole& console,
               const engine::debug::StatsOverlay& stats) {
  engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(kScreenW, kScreenH);

  const auto& p_tf = state.registry.GetComponent<engine::ecs::Transform2DComponent>(state.player);
  const auto& p_hp = state.registry.GetComponent<HealthComp>(state.player);
  const int room = static_cast<int>(p_tf.position.x / kScreenW) + 1;

  if (assets.font) {
    assets.font->DrawString("HP: " + std::to_string(static_cast<int>(p_hp.hp)) +
                                "  Gems: " + std::to_string(state.gems) +
                                "  Room: " + std::to_string(room) + "/5",
                            {16.0f, kScreenH - 28.0f}, engine::renderer::draw2d::Color::White());
    assets.font->DrawString(
        "WASD: Move | Space: Sword | E: Arrow (shoot through fire!) | ~: Console", {16.0f, 16.0f},
        engine::renderer::draw2d::Color::Cyan());
    if (state.victory) {
      assets.font->DrawString("VICTORY! Relic Claimed!", {320.0f, 280.0f},
                              engine::renderer::draw2d::Color::Yellow());
    } else if (state.game_over) {
      assets.font->DrawString("GAME OVER!", {380.0f, 280.0f},
                              engine::renderer::draw2d::Color::Red());
    }
  }

  console.Render(kScreenW, kScreenH, assets.font);
  stats.Render(kScreenW, kScreenH, assets.font);
  engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
}

}  // namespace action_adventure
