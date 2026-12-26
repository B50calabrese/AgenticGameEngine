#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr float kSpriteScale = 4.0f;
constexpr float kCompanionMoveSpeed = 160.0f;
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

enum class WeaponChoice {
  kSword = 0,
  kAxe = 1,
  kNone = 2,
};

const char* WeaponLabel(WeaponChoice w) {
  switch (w) {
    case WeaponChoice::kSword:
      return "iron_sword";
    case WeaponChoice::kAxe:
      return "battle_axe";
    case WeaponChoice::kNone:
      return "none";
  }
  return "none";
}

class CompositeSpritesTechDemo : public engine::app::Application {
 public:
  explicit CompositeSpritesTechDemo(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot(".");
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 16);

    frame_quads_.reserve(64);
    events_.reserve(8);

    std::string err;
    const std::string sockets_path =
        "demos/tech/composite_sprites/assets/packed/demo_knight.sockets.json";
    const std::string atlas_path =
        "demos/tech/composite_sprites/assets/packed/demo_knight_atlas.atlas.json";
    const std::string catalog_path =
        "demos/tech/composite_sprites/assets/packed/visual_catalog.json";

    if (!rigs_.LoadSocketsFile(sockets_path, &rig_id_, &err)) {
      std::cerr << "Failed to load sockets rig: " << err << std::endl;
      return;
    }
    if (!catalog_.LoadAtlasFile(atlas_path, &err)) {
      std::cerr << "Failed to load atlas: " << err << std::endl;
      return;
    }
    if (!catalog_.LoadCatalogFile(catalog_path, &err, &rigs_)) {
      std::cerr << "Failed to load visual catalog: " << err << std::endl;
      return;
    }
    assets_loaded_ = true;

    rig_ = rigs_.GetRig(rig_id_);
    if (rig_ != nullptr) {
      cloak_layer_idx_ = rig_->TryFindLayerIndex("back_cloak");
      main_hand_layer_idx_ = rig_->TryFindLayerIndex("main_hand");
    }

    // Configure hero (interactive showcase sprite, non-ECS value struct)
    hero_.rig_id = rig_id_;
    hero_.facing_idx = 0;  // SE
    EquipHeroDefaults();
    engine::renderer::sprites::SetAnimationByName(&hero_, rigs_, "idle", true);

    // Configure companion sprite (tests atomic 64-bit depth separation & per-slot tint)
    companion_.rig_id = rig_id_;
    companion_.facing_idx = 1;  // SW
    engine::renderer::sprites::EquipVisualByName(&companion_, rigs_, catalog_, "body_base");
    engine::renderer::sprites::EquipVisualByName(&companion_, rigs_, catalog_, "crimson_cloak");
    engine::renderer::sprites::EquipVisualByName(&companion_, rigs_, catalog_, "battle_axe");
    engine::renderer::sprites::EquipVisualByName(&companion_, rigs_, catalog_, "kite_shield");
    if (cloak_layer_idx_ != engine::renderer::sprites::kInvalidLayerIndex) {
      companion_.layers[cloak_layer_idx_].tint =
          engine::renderer::draw2d::Color(0.35f, 0.58f, 0.98f, 1.0f);
    }
    engine::renderer::sprites::SetAnimationByName(&companion_, rigs_, "idle", true);

    BindControls();
    debug_draw_.SetEnabled(true);

    std::cout << "Tech Demo (ECS-Agnostic Composite Sprites) initialized: rig_id=" << rig_id_
              << std::endl;
  }

  void OnShutdown() override {
    frame_quads_.clear();
    events_.clear();
    catalog_.Clear();
    rigs_.Clear();
    font_.reset();
    rig_ = nullptr;
    assets_loaded_ = false;
  }

  void OnUpdate(float dt) override {
    if (!assets_loaded_) {
      return;
    }
    using engine::input::Input;

    if (spark_timer_ > 0.0f) {
      spark_timer_ = std::max(0.0f, spark_timer_ - dt);
    }

    // Facing rotation (A/D or Left/Right)
    const int dir_count = (rig_ != nullptr && !rig_->directions.empty())
                              ? static_cast<int>(rig_->directions.size())
                              : 4;
    if (Input::IsActionJustPressed("dir_prev")) {
      hero_.facing_idx = static_cast<std::uint16_t>((hero_.facing_idx + dir_count - 1) % dir_count);
    }
    if (Input::IsActionJustPressed("dir_next")) {
      hero_.facing_idx = static_cast<std::uint16_t>((hero_.facing_idx + 1) % dir_count);
    }

    // Move companion up/down across hero's Y plane to verify atomic depth sorting
    if (Input::IsActionPressed("move_up")) {
      companion_pos_.y += kCompanionMoveSpeed * dt;
    }
    if (Input::IsActionPressed("move_down")) {
      companion_pos_.y -= kCompanionMoveSpeed * dt;
    }
    companion_pos_.y = std::clamp(companion_pos_.y, 170.0f, 490.0f);

    if (Input::IsActionJustPressed("mirror")) {
      hero_.mirror_x = !hero_.mirror_x;
    }
    if (Input::IsActionJustPressed("action")) {
      TriggerHeroAction();
    }
    if (Input::IsActionJustPressed("toggle_armor")) {
      ToggleArmor();
    }
    if (Input::IsActionJustPressed("toggle_cloak")) {
      ToggleCloak();
    }
    if (Input::IsActionJustPressed("toggle_helm")) {
      ToggleHelm();
    }
    if (Input::IsActionJustPressed("cycle_weapon")) {
      CycleWeapon();
    }
    if (Input::IsActionJustPressed("toggle_shield")) {
      ToggleShield();
    }
    if (Input::IsActionJustPressed("z_down")) {
      AdjustWeaponZBias(-1);
    }
    if (Input::IsActionJustPressed("z_up")) {
      AdjustWeaponZBias(+1);
    }
    if (Input::IsActionJustPressed("toggle_debug")) {
      debug_draw_.Toggle();
    }

    // Advance animations & capture emitted frame events
    engine::renderer::sprites::AdvanceCompositeAnimation(&hero_, rigs_, dt, &events_);
    for (const auto& ev : events_) {
      if (ev.event_name != nullptr) {
        last_event_ = ev.event_name;
        if (last_event_ == "hit_window") {
          const auto muzzle = engine::renderer::sprites::QuerySocketTransformByName(
              hero_, rigs_, "muzzle_fx", hero_pos_, kSpriteScale);
          if (muzzle.visible) {
            spark_pos_ = muzzle.position;
            spark_timer_ = kSparkDuration;
          }
        }
      }
    }

    if (hero_in_action_ && hero_.finished) {
      hero_in_action_ = false;
      engine::renderer::sprites::SetAnimationByName(&hero_, rigs_, "idle", true);
    }

    engine::renderer::sprites::AdvanceCompositeAnimation(&companion_, rigs_, dt, nullptr);
  }

  void OnRender(float width, float height) override {
    const auto w = static_cast<std::uint32_t>(width);
    const auto h = static_cast<std::uint32_t>(height);
    if (w == 0 || h == 0) {
      return;
    }

    const auto view_proj =
        engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);
    engine::renderer::hal::RenderCommand::SetViewport(0, 0, w, h);
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);

    DrawStageBackdrop(width, height);

    if (assets_loaded_) {
      // 1. Draw subtle ground shadows under foot pivots
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          companion_pos_, 26.0f, engine::renderer::draw2d::Color(0.03f, 0.04f, 0.06f, 0.45f), 20);
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          hero_pos_, 28.0f, engine::renderer::draw2d::Color(0.03f, 0.04f, 0.06f, 0.50f), 20);

      // 2. Build composite draw list into pre-reserved buffer (zero per-frame heap allocations)
      frame_quads_.clear();
      engine::renderer::sprites::BuildCompositeDrawList(hero_, rigs_, catalog_, hero_pos_,
                                                        -hero_pos_.y, kSpriteScale, &frame_quads_);
      engine::renderer::sprites::BuildCompositeDrawList(companion_, rigs_, catalog_, companion_pos_,
                                                        -companion_pos_.y, kSpriteScale,
                                                        &frame_quads_);

      // 3. Atomic 64-bit depth sort across both multi-layer characters
      std::stable_sort(frame_quads_.begin(), frame_quads_.end(),
                       [](const engine::renderer::sprites::CompositeQuad& a,
                          const engine::renderer::sprites::CompositeQuad& b) {
                         return a.sort_key < b.sort_key;
                       });
      engine::renderer::sprites::SubmitCompositeQuads(frame_quads_, nullptr);

      // 4. Hit-window socket spark feedback
      if (spark_timer_ > 0.0f) {
        const float t = 1.0f - (spark_timer_ / kSparkDuration);
        const float radius = 10.0f + t * 28.0f;
        const float alpha = 1.0f - t;
        engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
            spark_pos_, radius, engine::renderer::draw2d::Color(1.0f, 0.85f, 0.35f, alpha * 0.75f),
            20);
      }

      // 5. Socket & depth-line debug overlay
      if (debug_draw_.IsEnabled()) {
        QueueSocketDebugOverlay();
        debug_draw_.FlushInActiveBatch();
      }
    }

    RenderHud(width, height);

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

 private:
  void BindControls() {
    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("dir_prev", {KeyCode::A, KeyCode::Left});
    Input::BindAction("dir_next", {KeyCode::D, KeyCode::Right});
    Input::BindAction("move_up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("move_down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("mirror", {KeyCode::M});
    Input::BindAction("action", {KeyCode::Space});
    Input::BindAction("toggle_armor", {KeyCode::D1});
    Input::BindAction("toggle_cloak", {KeyCode::D2});
    Input::BindAction("toggle_helm", {KeyCode::D3});
    Input::BindAction("cycle_weapon", {KeyCode::D4});
    Input::BindAction("toggle_shield", {KeyCode::D5});
    Input::BindAction("z_down", {KeyCode::Z});
    Input::BindAction("z_up", {KeyCode::X});
    Input::BindAction("toggle_debug", {KeyCode::V});
  }

  void EquipHeroDefaults() {
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "body_base");
    armor_equipped_ = true;
    cloak_equipped_ = true;
    helm_equipped_ = true;
    shield_equipped_ = true;
    weapon_choice_ = WeaponChoice::kSword;
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "steel_armor");
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "crimson_cloak");
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "plumed_helm");
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "iron_sword");
    engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "kite_shield");
  }

  void TriggerHeroAction() {
    hero_in_action_ = true;
    engine::renderer::sprites::SetAnimationByName(&hero_, rigs_, "action", true);
  }

  void ToggleArmor() {
    armor_equipped_ = !armor_equipped_;
    if (armor_equipped_) {
      engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "steel_armor");
    } else {
      engine::renderer::sprites::UnequipLayerByName(&hero_, rigs_, "armor");
    }
  }

  void ToggleCloak() {
    cloak_equipped_ = !cloak_equipped_;
    if (cloak_equipped_) {
      engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "crimson_cloak");
    } else {
      engine::renderer::sprites::UnequipLayerByName(&hero_, rigs_, "back_cloak");
    }
  }

  void ToggleHelm() {
    helm_equipped_ = !helm_equipped_;
    if (helm_equipped_) {
      engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "plumed_helm");
    } else {
      engine::renderer::sprites::UnequipLayerByName(&hero_, rigs_, "helm");
    }
  }

  void CycleWeapon() {
    switch (weapon_choice_) {
      case WeaponChoice::kSword:
        weapon_choice_ = WeaponChoice::kAxe;
        engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "battle_axe", 0,
                                                     weapon_z_bias_);
        break;
      case WeaponChoice::kAxe:
        weapon_choice_ = WeaponChoice::kNone;
        engine::renderer::sprites::UnequipLayerByName(&hero_, rigs_, "main_hand");
        break;
      case WeaponChoice::kNone:
        weapon_choice_ = WeaponChoice::kSword;
        engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "iron_sword", 0,
                                                     weapon_z_bias_);
        break;
    }
  }

  void ToggleShield() {
    shield_equipped_ = !shield_equipped_;
    if (shield_equipped_) {
      engine::renderer::sprites::EquipVisualByName(&hero_, rigs_, catalog_, "kite_shield");
    } else {
      engine::renderer::sprites::UnequipLayerByName(&hero_, rigs_, "off_hand");
    }
  }

  void AdjustWeaponZBias(int delta) {
    weapon_z_bias_ =
        static_cast<std::int8_t>(std::clamp(static_cast<int>(weapon_z_bias_) + delta, -8, 8));
    if (main_hand_layer_idx_ != engine::renderer::sprites::kInvalidLayerIndex &&
        weapon_choice_ != WeaponChoice::kNone) {
      hero_.layers[main_hand_layer_idx_].z_bias = weapon_z_bias_;
    }
  }

  void DrawStageBackdrop(float width, float height) {
    const float stage_x = 390.0f;
    const float stage_w = width - stage_x - 24.0f;
    const float stage_y = 32.0f;
    const float stage_h = height - 64.0f;

    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        {stage_x, stage_y}, {stage_w, stage_h},
        engine::renderer::draw2d::Color(0.11f, 0.13f, 0.18f, 1.0f));
    engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
        stage_x, stage_y, stage_w, stage_h,
        engine::renderer::draw2d::Color(0.28f, 0.34f, 0.45f, 1.0f), 1.5f);

    // Subtle tile floor grid inside stage
    const engine::renderer::draw2d::Color grid_col(0.17f, 0.21f, 0.28f, 0.65f);
    for (float gx = stage_x + 48.0f; gx < stage_x + stage_w; gx += 48.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine({gx, stage_y}, {gx, stage_y + stage_h},
                                                            grid_col, 1.0f);
    }
    for (float gy = stage_y + 48.0f; gy < stage_y + stage_h; gy += 48.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine({stage_x, gy}, {stage_x + stage_w, gy},
                                                            grid_col, 1.0f);
    }
  }

  void QueueSocketDebugOverlay() {
    // Foot Y-depth reference lines
    debug_draw_.DrawLine({hero_pos_.x - 64.0f, hero_pos_.y}, {hero_pos_.x + 64.0f, hero_pos_.y},
                         engine::renderer::draw2d::Color::Yellow(), 1.5f);
    debug_draw_.DrawLine({companion_pos_.x - 64.0f, companion_pos_.y},
                         {companion_pos_.x + 64.0f, companion_pos_.y},
                         engine::renderer::draw2d::Color::Cyan(), 1.5f);

    const auto draw_socket = [&](const std::string& name,
                                 const engine::renderer::draw2d::Color& col, float ray_len) {
      const auto st = engine::renderer::sprites::QuerySocketTransformByName(
          hero_, rigs_, name, hero_pos_, kSpriteScale);
      if (!st.visible) {
        return;
      }
      debug_draw_.DrawCircle(st.position, 5.0f, col, 12, 1.5f);
      if (ray_len > 0.0f) {
        const float rad = st.rotation_deg * kDegToRad;
        const engine::math::Vector2 tip{st.position.x + std::cos(rad) * ray_len,
                                        st.position.y + std::sin(rad) * ray_len};
        debug_draw_.DrawLine(st.position, tip, col, 1.5f);
      }
    };

    draw_socket("main_hand", engine::renderer::draw2d::Color(1.0f, 0.25f, 0.90f, 1.0f), 44.0f);
    draw_socket("off_hand", engine::renderer::draw2d::Color(0.25f, 0.95f, 0.35f, 1.0f), 20.0f);
    draw_socket("helm_crest", engine::renderer::draw2d::Color(1.0f, 0.60f, 0.15f, 1.0f), 0.0f);
    draw_socket("muzzle_fx", engine::renderer::draw2d::Color(1.0f, 0.25f, 0.25f, 1.0f), 0.0f);
  }

  void RenderHud(float width, float height) {
    (void)width;
    ui_.BeginFrame(GetVirtualMousePosition());

    const engine::ui::Rect panel{20.0f, 28.0f, 348.0f, height - 56.0f};
    ui_.Panel(panel, engine::renderer::draw2d::Color(0.09f, 0.11f, 0.16f, 0.94f),
              engine::renderer::draw2d::Color(0.32f, 0.38f, 0.50f, 1.0f), 1.5f);

    if (font_) {
      float y = panel.y + panel.height - 32.0f;
      ui_.Label("COMPOSITE SPRITES (NO ECS)", {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.95f, 0.84f, 0.38f, 1.0f));
      y -= 26.0f;

      const std::string dir_name = (rig_ != nullptr && hero_.facing_idx < rig_->directions.size())
                                       ? rig_->directions[hero_.facing_idx]
                                       : "?";
      const std::string clip_name = (rig_ != nullptr && rig_->GetClip(hero_.clip_id) != nullptr)
                                        ? rig_->GetClip(hero_.clip_id)->name
                                        : "?";

      std::ostringstream info;
      info << "Facing: " << dir_name << "   MirrorX: " << (hero_.mirror_x ? "ON" : "OFF");
      ui_.Label(info.str(), {panel.x + 16.0f, y}, font_);
      y -= 22.0f;

      info.str("");
      info << "Clip: " << clip_name << " [frame " << hero_.frame_index << "]";
      ui_.Label(info.str(), {panel.x + 16.0f, y}, font_);
      y -= 22.0f;

      info.str("");
      info << "Weapon: " << WeaponLabel(weapon_choice_)
           << "  z_bias: " << static_cast<int>(weapon_z_bias_);
      ui_.Label(info.str(), {panel.x + 16.0f, y}, font_);
      y -= 22.0f;

      info.str("");
      info << "Last Event: " << last_event_;
      ui_.Label(info.str(), {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.55f, 0.90f, 0.65f, 1.0f));
      y -= 22.0f;

      const char* order_text = (hero_pos_.y < companion_pos_.y)
                                   ? "Depth: Hero IN FRONT of Companion"
                                   : "Depth: Companion IN FRONT of Hero";
      ui_.Label(order_text, {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.60f, 0.82f, 1.0f, 1.0f));
      y -= 32.0f;

      const float bw = 152.0f;
      const float bh = 30.0f;
      const float col2 = panel.x + 180.0f;

      if (ui_.Button("btn_prev_dir", {panel.x + 16.0f, y, bw, bh}, "Facing - (A)", font_)) {
        const int n = (rig_ != nullptr && !rig_->directions.empty())
                          ? static_cast<int>(rig_->directions.size())
                          : 4;
        hero_.facing_idx = static_cast<std::uint16_t>((hero_.facing_idx + n - 1) % n);
      }
      if (ui_.Button("btn_next_dir", {col2, y, bw, bh}, "Facing + (D)", font_)) {
        const int n = (rig_ != nullptr && !rig_->directions.empty())
                          ? static_cast<int>(rig_->directions.size())
                          : 4;
        hero_.facing_idx = static_cast<std::uint16_t>((hero_.facing_idx + 1) % n);
      }
      y -= 36.0f;

      if (ui_.Button("btn_action", {panel.x + 16.0f, y, bw, bh}, "Slash (Space)", font_)) {
        TriggerHeroAction();
      }
      if (ui_.Button("btn_mirror", {col2, y, bw, bh}, "MirrorX (M)", font_)) {
        hero_.mirror_x = !hero_.mirror_x;
      }
      y -= 36.0f;

      if (ui_.Button("btn_armor", {panel.x + 16.0f, y, bw, bh},
                     armor_equipped_ ? "Armor: ON (1)" : "Armor: OFF (1)", font_)) {
        ToggleArmor();
      }
      if (ui_.Button("btn_cloak", {col2, y, bw, bh},
                     cloak_equipped_ ? "Cloak: ON (2)" : "Cloak: OFF (2)", font_)) {
        ToggleCloak();
      }
      y -= 36.0f;

      if (ui_.Button("btn_helm", {panel.x + 16.0f, y, bw, bh},
                     helm_equipped_ ? "Helm: ON (3)" : "Helm: OFF (3)", font_)) {
        ToggleHelm();
      }
      if (ui_.Button("btn_weapon", {col2, y, bw, bh}, "Next Wpn (4)", font_)) {
        CycleWeapon();
      }
      y -= 36.0f;

      if (ui_.Button("btn_shield", {panel.x + 16.0f, y, bw, bh},
                     shield_equipped_ ? "Shield: ON (5)" : "Shield: OFF (5)", font_)) {
        ToggleShield();
      }
      if (ui_.Button("btn_debug", {col2, y, bw, bh},
                     debug_draw_.IsEnabled() ? "Sockets: ON (V)" : "Sockets: OFF (V)", font_)) {
        debug_draw_.Toggle();
      }
      y -= 36.0f;

      if (ui_.Button("btn_z_down", {panel.x + 16.0f, y, bw, bh}, "Wpn z_bias - (Z)", font_)) {
        AdjustWeaponZBias(-1);
      }
      if (ui_.Button("btn_z_up", {col2, y, bw, bh}, "Wpn z_bias + (X)", font_)) {
        AdjustWeaponZBias(+1);
      }
      y -= 38.0f;

      ui_.Label("W/S: Move Companion across Y depth", {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.76f, 0.80f, 0.88f, 1.0f));
      y -= 20.0f;
      ui_.Label("NW/NE flip cloak in front of torso.", {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.76f, 0.80f, 0.88f, 1.0f));
      y -= 20.0f;
      ui_.Label("No ECS Registry used in this demo.", {panel.x + 16.0f, y}, font_,
                engine::renderer::draw2d::Color(0.76f, 0.80f, 0.88f, 1.0f));
    }

    ui_.EndFrame();
  }

  static constexpr float kSparkDuration = 0.25f;

  engine::renderer::sprites::RigRegistry rigs_;
  engine::renderer::sprites::VisualCatalog catalog_;
  const engine::renderer::sprites::SocketRig* rig_ = nullptr;
  std::uint16_t rig_id_ = engine::renderer::sprites::kInvalidRigId;
  std::uint8_t cloak_layer_idx_ = engine::renderer::sprites::kInvalidLayerIndex;
  std::uint8_t main_hand_layer_idx_ = engine::renderer::sprites::kInvalidLayerIndex;
  bool assets_loaded_ = false;

  engine::renderer::sprites::CompositeSprite hero_{};
  engine::renderer::sprites::CompositeSprite companion_{};
  engine::math::Vector2 hero_pos_{820.0f, 320.0f};
  engine::math::Vector2 companion_pos_{745.0f, 375.0f};

  std::vector<engine::renderer::sprites::CompositeQuad> frame_quads_;
  std::vector<engine::renderer::sprites::CompositeAnimEvent> events_;

  bool armor_equipped_ = true;
  bool cloak_equipped_ = true;
  bool helm_equipped_ = true;
  bool shield_equipped_ = true;
  bool hero_in_action_ = false;
  WeaponChoice weapon_choice_ = WeaponChoice::kSword;
  std::int8_t weapon_z_bias_ = 0;

  std::string last_event_ = "none";
  engine::math::Vector2 spark_pos_{0.0f, 0.0f};
  float spark_timer_ = 0.0f;

  engine::debug::DebugDraw2D debug_draw_;
  engine::ui::UIContext ui_;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "AgenticGameEngine Tech Demo - Composite Sprites & Socket Pipeline";
  config.width = 1280;
  config.height = 720;
  config.vsync = true;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  CompositeSpritesTechDemo demo(std::move(config));
  return demo.Run();
}
