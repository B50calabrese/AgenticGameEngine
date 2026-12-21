#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kGridSize = 24;
constexpr float kTileW = 128.0f;
constexpr float kTileH = 64.0f;

struct WorldProp {
  std::string region;
  engine::math::Vector2 position;
  engine::math::Vector2 size;
  bool is_foliage = false;
  bool is_brazier = false;
};

struct Firefly {
  engine::math::Vector2 anchor;
  float phase = 0.0f;
  float radius = 28.0f;
  engine::renderer::draw2d::Color color;
};

engine::math::Vector2 IsoToWorld(int gx, int gy) {
  const float x = static_cast<float>(gx - gy) * (kTileW * 0.5f);
  const float y = static_cast<float>(gx + gy) * (kTileH * 0.5f);
  return {x, y};
}

std::shared_ptr<engine::renderer::hal::Texture2D> LoadAssetTexture(
    const std::string& rel_path, engine::renderer::hal::TextureWrap wrap,
    engine::renderer::hal::TextureFilter filter) {
  engine::renderer::hal::TextureSpecification spec;
  spec.wrap = wrap;
  spec.filter = filter;
  spec.generate_mips = true;
  return engine::renderer::hal::Texture2D::Create(
      engine::assets::AssetManager::ResolvePath(rel_path), spec);
}

class WorldRenderingDemoApp : public engine::app::Application {
 public:
  explicit WorldRenderingDemoApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 15);

    BindControls();
    LoadTexturesAndAtlas();
    SetupMaterials();
    BuildProceduralWorld();
    SetupCamera();

    std::cout << "Tech Demo (World Rendering Primitives) started. Regions="
              << atlas_.GetRegionCount() << " Props=" << props_.size() << "\n";
  }

  void OnUpdate(float dt) override {
    elapsed_ += dt;

    HandleToggles();
    UpdateHeroMovement(dt);
    UpdateCamera(dt);

    if (water_mat_) {
      water_mat_->SetFloat("u_Time", elapsed_);
    }
    if (foliage_mat_) {
      foliage_mat_->SetFloat("u_Time", elapsed_);
    }
  }

  void OnRender(float width, float height) override {
    camera_.viewport_width = width;
    camera_.viewport_height = height;

    engine::renderer::hal::RenderCommand::SetClearColor(
        engine::renderer::draw2d::Color(0.06f, 0.09f, 0.11f, 1.0f));
    engine::renderer::hal::RenderCommand::Clear();

    const engine::math::Matrix4 vp = engine::ecs::Camera2DSystem::GetViewProjection(camera_);
    const engine::ecs::CameraBounds2D bounds =
        engine::ecs::Camera2DSystem::GetVisibleBounds(camera_);

    engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
    if (cull_enabled_) {
      engine::renderer::draw2d::PrimitiveRenderer::SetCullBounds(bounds.min, bounds.max);
    } else {
      engine::renderer::draw2d::PrimitiveRenderer::ClearCullBounds();
    }

    SubmitWorldLayers();
    queue_.Flush(vp);

    engine::renderer::draw2d::PrimitiveRenderer::ClearCullBounds();
    const auto stats = engine::renderer::draw2d::PrimitiveRenderer::GetStats();
    RenderHud(width, height, stats);
  }

  void OnShutdown() override {
    engine::renderer::draw2d::PrimitiveRenderer::ClearCullBounds();
    queue_.Clear();
    ground_mat_.reset();
    water_mat_.reset();
    foliage_mat_.reset();
    atlas_.Clear();
    atlas_.SetTexture(nullptr);
    water_tex_.reset();
    macro_noise_tex_.reset();
    canopy_shadow_tex_.reset();
    glow_tex_.reset();
    font_.reset();
  }

 private:
  void BindControls() {
    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("move_left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("move_right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("move_up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("move_down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("zoom_out", {KeyCode::Q});
    Input::BindAction("zoom_in", {KeyCode::E});
    Input::BindAction("toggle_ground_mat", {KeyCode::D1});
    Input::BindAction("toggle_water_mat", {KeyCode::D2});
    Input::BindAction("toggle_foliage_mat", {KeyCode::D3});
    Input::BindAction("toggle_additive", {KeyCode::D4});
    Input::BindAction("toggle_cull", {KeyCode::C});
  }

  void LoadTexturesAndAtlas() {
    using engine::renderer::hal::TextureFilter;
    using engine::renderer::hal::TextureWrap;

    auto atlas_tex = LoadAssetTexture("demos/assets/world_atlas.png", TextureWrap::kClampToEdge,
                                      TextureFilter::kLinear);
    atlas_.SetTexture(atlas_tex);

    // Top row: isometric ground tiles (center pivot)
    atlas_.AddPixelRect("tile_grass", 0.0f, 0.0f, 512.0f, 257.0f, {0.5f, 0.5f});
    atlas_.AddPixelRect("tile_dirt", 512.0f, 0.0f, 512.0f, 260.0f, {0.5f, 0.5f});
    atlas_.AddPixelRect("tile_stone", 1024.0f, 0.0f, 511.0f, 260.0f, {0.5f, 0.5f});
    atlas_.AddPixelRect("tile_water", 1536.0f, 0.0f, 512.0f, 256.0f, {0.5f, 0.5f});

    // Elevation blocks & decals
    atlas_.AddPixelRect("block_grass", 2.0f, 260.0f, 507.0f, 420.0f, {0.5f, 0.25f});
    atlas_.AddPixelRect("block_stone", 514.0f, 260.0f, 508.0f, 425.0f, {0.5f, 0.25f});
    atlas_.AddPixelRect("block_stairs", 1026.0f, 260.0f, 509.0f, 426.0f, {0.5f, 0.25f});
    atlas_.AddPixelRect("moss_patch", 1624.0f, 504.0f, 336.0f, 152.0f, {0.5f, 0.5f});

    // Trees & swaying foliage (bottom-center pivot for Y-sorting & root anchoring)
    atlas_.AddPixelRect("tree_leafy", 8.0f, 704.0f, 496.0f, 648.0f, {0.5f, 0.08f});
    atlas_.AddPixelRect("tree_dead", 552.0f, 752.0f, 440.0f, 600.0f, {0.5f, 0.08f});
    atlas_.AddPixelRect("tall_grass", 1040.0f, 728.0f, 312.0f, 280.0f, {0.5f, 0.10f});
    atlas_.AddPixelRect("fern", 1376.0f, 752.0f, 320.0f, 248.0f, {0.5f, 0.10f});
    atlas_.AddPixelRect("bramble", 1704.0f, 760.0f, 336.0f, 240.0f, {0.5f, 0.10f});
    atlas_.AddPixelRect("log", 1008.0f, 1064.0f, 352.0f, 248.0f, {0.5f, 0.15f});
    atlas_.AddPixelRect("stump", 1376.0f, 1056.0f, 320.0f, 280.0f, {0.5f, 0.15f});
    atlas_.AddPixelRect("bush", 1720.0f, 1104.0f, 320.0f, 216.0f, {0.5f, 0.12f});

    // Ruins, rocks & interactive props
    atlas_.AddPixelRect("obelisk", 96.0f, 1376.0f, 224.0f, 320.0f, {0.5f, 0.10f});
    atlas_.AddPixelRect("rock_moss", 440.0f, 1408.0f, 352.0f, 264.0f, {0.5f, 0.12f});
    atlas_.AddPixelRect("rock_cluster", 840.0f, 1416.0f, 368.0f, 264.0f, {0.5f, 0.12f});
    atlas_.AddPixelRect("pillar", 1296.0f, 1376.0f, 248.0f, 320.0f, {0.5f, 0.10f});
    atlas_.AddPixelRect("brazier", 1728.0f, 1440.0f, 232.0f, 224.0f, {0.5f, 0.15f});
    atlas_.AddPixelRect("hero", 80.0f, 1736.0f, 168.0f, 288.0f, {0.5f, 0.08f});
    atlas_.AddPixelRect("chest", 384.0f, 1768.0f, 248.0f, 240.0f, {0.5f, 0.15f});
    atlas_.AddPixelRect("barrel_crate", 736.0f, 1752.0f, 248.0f, 264.0f, {0.5f, 0.12f});
    atlas_.AddPixelRect("palisade", 1056.0f, 1736.0f, 280.0f, 280.0f, {0.5f, 0.12f});
    atlas_.AddPixelRect("skeleton", 1368.0f, 1800.0f, 328.0f, 200.0f, {0.5f, 0.25f});
    atlas_.AddPixelRect("brick_ruin", 1720.0f, 1768.0f, 312.0f, 240.0f, {0.5f, 0.12f});

    water_tex_ = LoadAssetTexture("demos/assets/water_tile.jpeg", TextureWrap::kRepeat,
                                  TextureFilter::kLinear);
    macro_noise_tex_ = LoadAssetTexture("demos/assets/macro_noise.jpeg", TextureWrap::kRepeat,
                                        TextureFilter::kLinear);
    canopy_shadow_tex_ = LoadAssetTexture("demos/assets/canopy_shadow.jpeg", TextureWrap::kRepeat,
                                          TextureFilter::kLinear);
    glow_tex_ = LoadAssetTexture("demos/assets/glow.png", TextureWrap::kClampToEdge,
                                 TextureFilter::kLinear);
  }

  void SetupMaterials() {
    ground_mat_ = engine::renderer::draw2d::Material2D::CreatePreset(
        engine::renderer::draw2d::MaterialPreset::WorldSpaceModulate);
    if (ground_mat_) {
      ground_mat_->SetAuxTexture(0, macro_noise_tex_);
      ground_mat_->SetAuxTexture(1, canopy_shadow_tex_);
      ground_mat_->SetFloat("u_NoiseScale", 0.0012f);
      ground_mat_->SetFloat("u_NoiseStrength", 0.45f);
      ground_mat_->SetFloat("u_ShadowScale", 0.0008f);
      ground_mat_->SetFloat("u_ShadowStrength", 0.40f);
    }

    water_mat_ = engine::renderer::draw2d::Material2D::CreatePreset(
        engine::renderer::draw2d::MaterialPreset::UVScroll);
    if (water_mat_) {
      water_mat_->SetFloat2("u_ScrollSpeed", {0.03f, 0.015f});
      water_mat_->SetFloat("u_ShimmerAmount", 0.25f);
    }

    foliage_mat_ = engine::renderer::draw2d::Material2D::CreatePreset(
        engine::renderer::draw2d::MaterialPreset::FoliageSway);
    if (foliage_mat_) {
      foliage_mat_->SetFloat("u_SwaySpeed", 2.2f);
      foliage_mat_->SetFloat("u_SwayAmount", 0.015f);
    }
  }

  void BuildProceduralWorld() {
    tiles_.resize(kGridSize * kGridSize);
    for (int gy = 0; gy < kGridSize; ++gy) {
      for (int gx = 0; gx < kGridSize; ++gx) {
        const float dx = static_cast<float>(gx - kGridSize / 2);
        const float dy = static_cast<float>(gy - kGridSize / 2);
        const float dist = std::sqrt(dx * dx + dy * dy);
        const float elevation = engine::math::ValueNoise2D(static_cast<float>(gx) * 0.20f,
                                                           static_cast<float>(gy) * 0.20f, 1337u);
        const float detail = engine::math::Hash2DFloat01(gx, gy, 42u);

        std::string tile_region = "tile_grass";
        if (dist <= 2.6f) {
          tile_region = "tile_stone";
        } else if (elevation < 0.30f && dist > 3.2f) {
          tile_region = "tile_water";
        } else if (elevation < 0.42f || detail < 0.18f) {
          tile_region = "tile_dirt";
        }

        tiles_[static_cast<std::size_t>(gy * kGridSize + gx)] = tile_region;

        const engine::math::Vector2 world_pt = IsoToWorld(gx, gy);

        // Scatter props deterministically on dry tiles outside central hero spot
        if (tile_region == "tile_water" || (gx == 12 && gy == 12)) {
          continue;
        }
        if (dist <= 2.6f) {
          if (gx == 12 && gy == 14) {
            props_.push_back({"obelisk", world_pt, {82.0f, 118.0f}, false, false});
          } else if ((gx == 10 && gy == 12) || (gx == 14 && gy == 12)) {
            props_.push_back({"brazier", world_pt, {54.0f, 52.0f}, false, true});
          } else if ((gx == 10 && gy == 14) || (gx == 14 && gy == 14)) {
            props_.push_back({"pillar", world_pt, {72.0f, 94.0f}, false, false});
          } else if (gx == 13 && gy == 11) {
            props_.push_back({"chest", world_pt, {58.0f, 56.0f}, false, false});
          } else if (gx == 11 && gy == 11) {
            props_.push_back({"barrel_crate", world_pt, {56.0f, 60.0f}, false, false});
          }
          continue;
        }

        const float roll = engine::math::Hash2DFloat01(gx, gy, 9001u);
        if (roll < 0.07f) {
          props_.push_back({"tree_leafy", world_pt, {140.0f, 182.0f}, true, false});
        } else if (roll < 0.10f) {
          props_.push_back({"tree_dead", world_pt, {126.0f, 168.0f}, true, false});
        } else if (roll < 0.18f) {
          props_.push_back({"tall_grass", world_pt, {72.0f, 66.0f}, true, false});
        } else if (roll < 0.24f) {
          props_.push_back({"fern", world_pt, {74.0f, 58.0f}, true, false});
        } else if (roll < 0.28f) {
          props_.push_back({"bush", world_pt, {78.0f, 56.0f}, true, false});
        } else if (roll < 0.31f) {
          props_.push_back({"rock_moss", world_pt, {76.0f, 58.0f}, false, false});
        } else if (roll < 0.33f) {
          props_.push_back({"rock_cluster", world_pt, {82.0f, 58.0f}, false, false});
        } else if (roll < 0.345f) {
          props_.push_back({"stump", world_pt, {68.0f, 58.0f}, false, false});
        } else if (roll < 0.36f) {
          props_.push_back({"log", world_pt, {76.0f, 54.0f}, false, false});
        } else if (roll < 0.37f) {
          props_.push_back({"brick_ruin", world_pt, {76.0f, 58.0f}, false, false});
        }
      }
    }

    hero_pos_ = IsoToWorld(12, 12);

    // Ambient orbiting fireflies
    for (int i = 0; i < 14; ++i) {
      const float rx = (engine::math::Hash2DFloat01(i, 1, 77u) - 0.5f) * 900.0f;
      const float ry = engine::math::Hash2DFloat01(i, 2, 77u) * 1400.0f + 100.0f;
      const bool cyan = (i % 3 == 0);
      fireflies_.push_back({{rx, ry},
                            static_cast<float>(i) * 1.17f,
                            24.0f + engine::math::Hash2DFloat01(i, 3, 77u) * 32.0f,
                            cyan ? engine::renderer::draw2d::Color(0.35f, 0.90f, 1.0f, 0.70f)
                                 : engine::renderer::draw2d::Color(1.0f, 0.82f, 0.30f, 0.75f)});
    }
  }

  void SetupCamera() {
    camera_.position = hero_pos_;
    camera_.zoom = 1.0f;
    camera_.viewport_width = static_cast<float>(GetConfig().width);
    camera_.viewport_height = static_cast<float>(GetConfig().height);
    camera_.follow_smoothing = 8.0f;
  }

  void HandleToggles() {
    using engine::input::Input;
    if (Input::IsActionJustPressed("toggle_ground_mat")) {
      use_ground_mat_ = !use_ground_mat_;
    }
    if (Input::IsActionJustPressed("toggle_water_mat")) {
      use_water_mat_ = !use_water_mat_;
    }
    if (Input::IsActionJustPressed("toggle_foliage_mat")) {
      use_foliage_mat_ = !use_foliage_mat_;
    }
    if (Input::IsActionJustPressed("toggle_additive")) {
      use_additive_fx_ = !use_additive_fx_;
    }
    if (Input::IsActionJustPressed("toggle_cull")) {
      cull_enabled_ = !cull_enabled_;
    }
  }

  void UpdateHeroMovement(float dt) {
    using engine::input::Input;
    engine::math::Vector2 move(0.0f, 0.0f);
    if (Input::IsActionPressed("move_left")) {
      move.x -= 1.0f;
    }
    if (Input::IsActionPressed("move_right")) {
      move.x += 1.0f;
    }
    if (Input::IsActionPressed("move_up")) {
      move.y += 1.0f;
    }
    if (Input::IsActionPressed("move_down")) {
      move.y -= 1.0f;
    }

    if (move.x < -0.1f) {
      hero_flip_x_ = true;
    } else if (move.x > 0.1f) {
      hero_flip_x_ = false;
    }

    const float len = std::sqrt(move.x * move.x + move.y * move.y);
    if (len > 0.0f) {
      constexpr float kSpeed = 240.0f;
      hero_pos_.x += (move.x / len) * kSpeed * dt;
      hero_pos_.y += (move.y / len) * kSpeed * dt;
    }

    if (Input::IsActionPressed("zoom_out")) {
      camera_.zoom = std::max(0.50f, camera_.zoom - 0.8f * dt);
    }
    if (Input::IsActionPressed("zoom_in")) {
      camera_.zoom = std::min(2.00f, camera_.zoom + 0.8f * dt);
    }
  }

  void UpdateCamera(float dt) {
    const float alpha = 1.0f - std::exp(-camera_.follow_smoothing * dt);
    camera_.position.x += (hero_pos_.x - camera_.position.x) * alpha;
    camera_.position.y += (hero_pos_.y - camera_.position.y) * alpha;
  }

  void SubmitWorldLayers() {
    using engine::renderer::draw2d::Color;
    using engine::renderer::draw2d::RenderQueue;
    using engine::renderer::draw2d::SpriteDrawParams;
    using engine::renderer::hal::BlendMode;

    // Layer 0: Tiled UV-scrolling water backdrop under the island
    const auto active_water_mat = use_water_mat_ ? water_mat_ : nullptr;
    constexpr float kWaterTile = 512.0f;
    for (int wy = -1; wy < 4; ++wy) {
      for (int wx = -4; wx < 4; ++wx) {
        queue_.SubmitTexturedQuad(
            {static_cast<float>(wx) * kWaterTile, static_cast<float>(wy) * kWaterTile},
            {kWaterTile, kWaterTile}, water_tex_, Color::White(), 0.0f, 0.0f, 0, BlendMode::kAlpha,
            active_water_mat);
      }
    }

    // Layer 1: Isometric terrain grid modulated in world space across tile seams
    const auto active_ground_mat = use_ground_mat_ ? ground_mat_ : nullptr;
    SpriteDrawParams tile_params;
    tile_params.pivot = {0.5f, 0.5f};
    tile_params.anchor_at_pivot = true;

    for (int gy = kGridSize - 1; gy >= 0; --gy) {
      for (int gx = kGridSize - 1; gx >= 0; --gx) {
        const std::string& reg = tiles_[static_cast<std::size_t>(gy * kGridSize + gx)];
        const engine::math::Vector2 pos = IsoToWorld(gx, gy);
        const float z = RenderQueue::ComputeYSortZ(pos.y, 0.0f, 0.0001f);
        if (reg == "tile_water") {
          SpriteDrawParams water_tile_params = tile_params;
          water_tile_params.tint = Color(0.85f, 0.95f, 1.0f, 0.72f);
          queue_.SubmitRegion(pos, {kTileW, kTileH}, atlas_, reg, water_tile_params, z, 1,
                              BlendMode::kAlpha, active_water_mat);
        } else {
          queue_.SubmitRegion(pos, {kTileW, kTileH}, atlas_, reg, tile_params, z, 1,
                              BlendMode::kAlpha, active_ground_mat);
        }
      }
    }

    // Layer 2: Y-sorted props, hero, and swaying trees/foliage
    const auto active_foliage_mat = use_foliage_mat_ ? foliage_mat_ : nullptr;
    for (const auto& prop : props_) {
      const auto* reg = atlas_.GetRegion(prop.region);
      if (reg == nullptr) {
        continue;
      }
      SpriteDrawParams p;
      p.pivot = reg->default_pivot;
      p.anchor_at_pivot = true;
      const float z = RenderQueue::ComputeYSortZ(prop.position.y, 0.0f, 0.0001f);
      queue_.SubmitRegion(prop.position, prop.size, atlas_, prop.region, p, z, 2, BlendMode::kAlpha,
                          prop.is_foliage ? active_foliage_mat : nullptr);

      if (prop.is_brazier && use_additive_fx_ && glow_tex_) {
        const float flicker = 0.85f + 0.15f * std::sin(elapsed_ * 11.0f + prop.position.x * 0.1f);
        const float glow_sz = 190.0f * flicker;
        SpriteDrawParams gp;
        gp.pivot = {0.5f, 0.5f};
        gp.anchor_at_pivot = true;
        gp.tint = Color(1.0f, 0.55f, 0.18f, 0.75f);
        queue_.SubmitTexturedQuad({prop.position.x, prop.position.y + 34.0f}, {glow_sz, glow_sz},
                                  glow_tex_, gp, 0.0f, 3, BlendMode::kAdditive, nullptr);
      }
    }

    // Controllable hero sprite
    if (const auto* hero_reg = atlas_.GetRegion("hero")) {
      SpriteDrawParams hp;
      hp.pivot = hero_reg->default_pivot;
      hp.anchor_at_pivot = true;
      hp.flip_x = hero_flip_x_;
      const float hz = RenderQueue::ComputeYSortZ(hero_pos_.y, 0.0f, 0.0001f);
      queue_.SubmitRegion(hero_pos_, {54.0f, 92.0f}, atlas_, "hero", hp, hz, 2, BlendMode::kAlpha,
                          nullptr);
    }

    // Layer 3: Additive orbiting fireflies
    if (use_additive_fx_ && glow_tex_) {
      for (const auto& f : fireflies_) {
        const float x = f.anchor.x + std::cos(elapsed_ * 1.4f + f.phase) * f.radius;
        const float y = f.anchor.y + std::sin(elapsed_ * 2.1f + f.phase) * (f.radius * 0.6f);
        const float pulse = 0.65f + 0.35f * std::sin(elapsed_ * 4.0f + f.phase);
        SpriteDrawParams fp;
        fp.pivot = {0.5f, 0.5f};
        fp.anchor_at_pivot = true;
        fp.tint = Color(f.color.r, f.color.g, f.color.b, f.color.a * pulse);
        queue_.SubmitTexturedQuad({x, y}, {56.0f, 56.0f}, glow_tex_, fp, 0.0f, 3,
                                  BlendMode::kAdditive, nullptr);
      }
    }
  }

  void RenderHud(float width, float height,
                 const engine::renderer::draw2d::PrimitiveRenderer::Statistics& s) {
    if (!font_ || !font_->GetAtlasTexture()) {
      return;
    }

    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height, false);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        10.0f, height - 62.0f, width - 20.0f, 52.0f,
        engine::renderer::draw2d::Color(0.05f, 0.07f, 0.09f, 0.78f));

    std::ostringstream line1;
    line1 << "World Rendering Primitives | WASD: Move | Q/E: Zoom ("
          << static_cast<int>(camera_.zoom * 100.0f) << "%) | Drawn Quads: " << s.quad_count
          << " | Culled: " << s.culled_quad_count << " | DrawCalls: " << s.draw_calls;

    std::ostringstream line2;
    line2 << "[1] WorldSpaceMod: " << (use_ground_mat_ ? "ON" : "OFF")
          << "  [2] UVScroll: " << (use_water_mat_ ? "ON" : "OFF")
          << "  [3] FoliageSway: " << (use_foliage_mat_ ? "ON" : "OFF")
          << "  [4] AdditiveFX: " << (use_additive_fx_ ? "ON" : "OFF")
          << "  [C] ViewportCull: " << (cull_enabled_ ? "ON" : "OFF");

    font_->DrawString(line1.str(), {18.0f, height - 30.0f},
                      engine::renderer::draw2d::Color::White());
    font_->DrawString(line2.str(), {18.0f, height - 50.0f},
                      engine::renderer::draw2d::Color(0.76f, 0.90f, 0.84f, 1.0f));
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::renderer::sprites::TextureAtlas atlas_;
  std::shared_ptr<engine::renderer::hal::Texture2D> water_tex_;
  std::shared_ptr<engine::renderer::hal::Texture2D> macro_noise_tex_;
  std::shared_ptr<engine::renderer::hal::Texture2D> canopy_shadow_tex_;
  std::shared_ptr<engine::renderer::hal::Texture2D> glow_tex_;

  std::shared_ptr<engine::renderer::draw2d::Material2D> ground_mat_;
  std::shared_ptr<engine::renderer::draw2d::Material2D> water_mat_;
  std::shared_ptr<engine::renderer::draw2d::Material2D> foliage_mat_;

  std::vector<std::string> tiles_;
  std::vector<WorldProp> props_;
  std::vector<Firefly> fireflies_;

  engine::ecs::Camera2DComponent camera_;
  engine::renderer::draw2d::RenderQueue queue_;
  engine::math::Vector2 hero_pos_{0.0f, 0.0f};
  bool hero_flip_x_ = false;
  float elapsed_ = 0.0f;

  bool use_ground_mat_ = true;
  bool use_water_mat_ = true;
  bool use_foliage_mat_ = true;
  bool use_additive_fx_ = true;
  bool cull_enabled_ = true;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tech Demo - World Rendering Primitives & Surface Shaders";
  config.width = 1120;
  config.height = 640;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  WorldRenderingDemoApp app(std::move(config));
  return app.Run();
}
