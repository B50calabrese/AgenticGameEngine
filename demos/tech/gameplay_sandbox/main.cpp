#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kMapWidth = 64;
constexpr int kMapHeight = 14;
constexpr float kTileSize = 32.0f;
constexpr std::uint64_t kDemoSeed = 1337ULL;

constexpr int kTileSolidGround = 1;
constexpr int kTileOneWayPlatform = 2;

struct SharedSandboxState {
  float viewport_width = 960.0f;
  float viewport_height = 540.0f;
  float time_scale = 1.0f;
  bool paused = false;
  bool debug_draw_enabled = true;
  int pause_count = 0;
  int resume_count = 0;
  int spawned_orbs = 0;
  int collected_orbs = 0;
  int last_visible_tiles = 0;
  int total_collidable_tiles = 0;
  std::shared_ptr<engine::renderer::draw2d::Font> font;
};

class PlayScene : public engine::core::Scene {
 public:
  explicit PlayScene(SharedSandboxState* shared) : shared_(shared) {}

  void OnEnter() override {
    ResetWorld();
  }

  void OnExit() override {
    registry_ = engine::ecs::Registry();
    prop_entities_.clear();
    orb_entities_.clear();
    timers_.Clear();
  }

  void OnPause() override {
    ++shared_->pause_count;
  }

  void OnResume() override {
    ++shared_->resume_count;
  }

  void ResetWorld() {
    engine::physics::ResetPhysicsContacts(registry_);
    registry_ = engine::ecs::Registry();
    prop_entities_.clear();
    orb_entities_.clear();
    timers_.Clear();
    rng_.Seed(kDemoSeed);
    shared_->spawned_orbs = 0;
    shared_->collected_orbs = 0;

    // 1. Wide multi-layer Tilemap with solid floor/walls + one-way platforms
    tilemap_entity_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(tilemap_entity_);
    auto& tm = registry_.AddComponent<engine::ecs::TilemapComponent>(tilemap_entity_);
    tm.map.Resize(kMapWidth, kMapHeight, -1);
    tm.map.tile_size = kTileSize;
    tm.map.tile_flags[kTileSolidGround] = engine::renderer::tilemap::TileFlagBits::kSolid;
    tm.map.tile_flags[kTileOneWayPlatform] = engine::renderer::tilemap::TileFlagBits::kOneWay;
    tm.map.tile_colors[kTileSolidGround] =
        engine::renderer::draw2d::Color(0.24f, 0.30f, 0.40f, 1.0f);
    tm.map.tile_colors[kTileOneWayPlatform] =
        engine::renderer::draw2d::Color(0.25f, 0.78f, 0.65f, 1.0f);

    // Floor and boundary walls
    for (int x = 0; x < kMapWidth; ++x) {
      tm.map.SetTile(x, 0, kTileSolidGround);
      tm.map.SetTile(x, 1, kTileSolidGround);
    }
    for (int y = 2; y < kMapHeight; ++y) {
      tm.map.SetTile(0, y, kTileSolidGround);
      tm.map.SetTile(kMapWidth - 1, y, kTileSolidGround);
    }

    // Elevated staggered kOneWay platforms spanning the level
    for (int seg = 0; seg < 6; ++seg) {
      const int start_x = 4 + seg * 9;
      const int low_y = 4;
      const int high_y = 7;
      for (int dx = 0; dx < 5; ++dx) {
        if (start_x + dx < kMapWidth - 1) {
          tm.map.SetTile(start_x + dx, low_y, kTileOneWayPlatform);
        }
        if ((seg % 2 == 0) && start_x + 2 + dx < kMapWidth - 1) {
          tm.map.SetTile(start_x + 2 + dx, high_y, kTileOneWayPlatform);
        }
      }
    }
    tm.colliders_dirty = true;
    engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);

    // 2. Player with RigidBody2DComponent drag damping
    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Player");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(player_).position = {140.0f, 100.0f};
    auto& rb = registry_.AddComponent<engine::ecs::RigidBody2DComponent>(player_);
    rb.gravity_scale = 1.4f;
    rb.drag = 2.2f;
    jump_queued_ = false;
    auto& bc = registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(player_);
    bc.size = {26.0f, 36.0f};

    // 3. Camera2D following player with deadzone & level bounds
    camera_ = registry_.CreateEntity();
    auto& cam = registry_.AddComponent<engine::ecs::Camera2DComponent>(camera_);
    cam.position = {320.0f, 220.0f};
    cam.viewport_width = shared_->viewport_width;
    cam.viewport_height = shared_->viewport_height;
    cam.target = player_;
    cam.follow_smoothing = 8.0f;
    cam.deadzone = {55.0f, 35.0f};
    cam.clamp_to_bounds = true;
    cam.bounds_min = {0.0f, 0.0f};
    cam.bounds_max = {kMapWidth * kTileSize, kMapHeight * kTileSize + 180.0f};

    // 4. Deterministic seeded Y-sorted props placed across the world
    for (int i = 0; i < 14; ++i) {
      const auto prop = registry_.CreateEntity();
      const float px = rng_.RangeFloat(96.0f, (kMapWidth - 3) * kTileSize);
      const float py = rng_.RangeFloat(64.0f, 140.0f);
      registry_.AddComponent<engine::ecs::Transform2DComponent>(prop).position = {px, py};
      auto& sp = registry_.AddComponent<engine::ecs::SpriteComponent>(prop);
      sp.size = {24.0f, 44.0f};
      sp.color =
          engine::renderer::draw2d::Color(0.35f + rng_.NextFloat() * 0.25f, 0.55f, 0.30f, 1.0f);
      prop_entities_.push_back(prop);
    }

    // 5. Repeating TimerManager job spawning seeded collectible orbs
    SpawnOrb();
    timers_.Every(1.8f, [this]() { SpawnOrb(); });
  }

  void OnUpdate(engine::core::Timestep) override {
    if (engine::input::Input::IsActionJustPressed("jump")) {
      jump_queued_ = true;
    }
  }

  void OnFixedUpdate(engine::core::Timestep fixed_dt) override {
    const float dt = fixed_dt.GetSeconds();
    if (dt <= 0.0f || !registry_.IsAlive(player_)) {
      return;
    }

    auto& rb = registry_.GetComponent<engine::ecs::RigidBody2DComponent>(player_);
    const float accel = 950.0f;
    if (engine::input::Input::IsActionPressed("left")) {
      rb.velocity.x -= accel * dt;
    }
    if (engine::input::Input::IsActionPressed("right")) {
      rb.velocity.x += accel * dt;
    }

    if (jump_queued_) {
      if (rb.velocity.y <= 5.0f && IsPlayerGrounded()) {
        rb.velocity.y = 580.0f;
      }
      jump_queued_ = false;
    }

    engine::physics::StepPhysics2D(registry_, dt);
    engine::ecs::Camera2DSystem::Update(registry_, dt);
    timers_.Update(dt);

    // Collect orbs overlapped by player
    const auto& ptf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    const auto& pbc = registry_.GetComponent<engine::ecs::BoxCollider2DComponent>(player_);
    const auto hits = engine::physics::OverlapBox(
        registry_, ptf.position, {ptf.position.x + pbc.size.x, ptf.position.y + pbc.size.y});
    for (const auto eid : hits) {
      if (eid == player_) {
        continue;
      }
      if (const auto* bc = registry_.TryGetComponent<engine::ecs::BoxCollider2DComponent>(eid);
          bc != nullptr && bc->is_trigger && registry_.IsAlive(eid)) {
        registry_.QueueDestroy(eid);
        ++shared_->collected_orbs;
      }
    }
    registry_.FlushDestroyed();
  }

  void OnRender() override {
    auto* cam = registry_.TryGetComponent<engine::ecs::Camera2DComponent>(camera_);
    auto* tm = registry_.TryGetComponent<engine::ecs::TilemapComponent>(tilemap_entity_);
    if (cam == nullptr || tm == nullptr) {
      return;
    }
    cam->viewport_width = shared_->viewport_width;
    cam->viewport_height = shared_->viewport_height;

    const auto vp = engine::ecs::Camera2DSystem::GetViewProjection(*cam);
    const auto bounds = engine::ecs::Camera2DSystem::GetVisibleBounds(*cam);
    const auto range = engine::renderer::tilemap::ComputeVisibleTileRange(tm->map, {0.0f, 0.0f},
                                                                          bounds.min, bounds.max);
    shared_->last_visible_tiles = (range.max_x - range.min_x) * (range.max_y - range.min_y);
    shared_->total_collidable_tiles = static_cast<int>(tm->baked_collider_entities.size());

    // 1. Parallax mountain silhouettes in world space
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(vp);
    for (int i = 0; i < 8; ++i) {
      const engine::math::Vector2 base_far{static_cast<float>(i) * 260.0f - 100.0f, 90.0f};
      const engine::math::Vector2 p_far =
          engine::renderer::draw2d::RenderQueue::ComputeParallaxPosition(base_far, cam->position,
                                                                         {0.20f, 0.15f});
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          p_far, {180.0f, 160.0f}, engine::renderer::draw2d::Color(0.11f, 0.14f, 0.22f, 1.0f));

      const engine::math::Vector2 base_mid{static_cast<float>(i) * 240.0f - 60.0f, 64.0f};
      const engine::math::Vector2 p_mid =
          engine::renderer::draw2d::RenderQueue::ComputeParallaxPosition(base_mid, cam->position,
                                                                         {0.50f, 0.30f});
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          p_mid, {140.0f, 110.0f}, engine::renderer::draw2d::Color(0.15f, 0.20f, 0.29f, 1.0f));
    }

    // 2. Frustum-culled tilemap rendering
    engine::ecs::TilemapSystem::Render(registry_, bounds.min, bounds.max);
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

    // 3. Y-sorted props, orbs, and player through RenderQueue
    render_queue_.Clear();
    for (const auto prop : prop_entities_) {
      if (!registry_.IsAlive(prop)) {
        continue;
      }
      const auto& tf = registry_.GetComponent<engine::ecs::Transform2DComponent>(prop);
      const auto& sp = registry_.GetComponent<engine::ecs::SpriteComponent>(prop);
      render_queue_.SubmitQuad(
          tf.position, sp.size, sp.color,
          engine::renderer::draw2d::RenderQueue::ComputeYSortZ(tf.position.y, 1.0f));
    }
    for (const auto orb : orb_entities_) {
      if (!registry_.IsAlive(orb)) {
        continue;
      }
      const auto& tf = registry_.GetComponent<engine::ecs::Transform2DComponent>(orb);
      render_queue_.SubmitQuad(
          tf.position, {16.0f, 16.0f}, engine::renderer::draw2d::Color::Yellow(),
          engine::renderer::draw2d::RenderQueue::ComputeYSortZ(tf.position.y, 1.0f));
    }
    if (registry_.IsAlive(player_)) {
      const auto& ptf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
      render_queue_.SubmitQuad(
          ptf.position, {26.0f, 36.0f}, engine::renderer::draw2d::Color::Cyan(),
          engine::renderer::draw2d::RenderQueue::ComputeYSortZ(ptf.position.y, 1.0f));
    }
    render_queue_.Flush(vp);

    // 4. DebugDraw2D overlay (colliders, tilemap AABBs, camera bounds, live mouse raycast)
    debug_draw_.SetEnabled(shared_->debug_draw_enabled);
    if (debug_draw_.IsEnabled()) {
      debug_draw_.DrawColliders(registry_);
      debug_draw_.DrawTilemapColliders(registry_);
      debug_draw_.DrawCameraBounds(*cam);

      if (registry_.IsAlive(player_)) {
        const auto& ptf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
        const engine::math::Vector2 ray_origin{ptf.position.x + 13.0f, ptf.position.y + 18.0f};
        const engine::math::Vector2 mouse_bl =
            engine::input::Input::GetMousePositionBottomLeft(shared_->viewport_height);
        const engine::math::Vector2 mouse_world =
            engine::ecs::Camera2DSystem::ScreenToWorld(*cam, mouse_bl);
        const engine::math::Vector2 ray_dir{mouse_world.x - ray_origin.x,
                                            mouse_world.y - ray_origin.y};
        const auto hit = engine::physics::Raycast2D(registry_, ray_origin, ray_dir, 320.0f,
                                                    0xFFFFFFFFu, player_);
        debug_draw_.DrawRayHit(ray_origin, ray_dir, 320.0f, hit);
      }
      debug_draw_.Flush(vp);
    }
  }

 private:
  bool IsPlayerGrounded() const {
    const auto& tf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    const auto& bc = registry_.GetComponent<engine::ecs::BoxCollider2DComponent>(player_);
    const auto under =
        engine::physics::OverlapBox(registry_, {tf.position.x + 2.0f, tf.position.y - 3.0f},
                                    {tf.position.x + bc.size.x - 2.0f, tf.position.y + 1.0f});
    for (const auto eid : under) {
      if (eid == player_) {
        continue;
      }
      const auto* obc = registry_.TryGetComponent<engine::ecs::BoxCollider2DComponent>(eid);
      if (obc == nullptr || obc->is_trigger) {
        continue;
      }
      if (!obc->is_one_way) {
        return true;
      }
      const auto& otf = registry_.GetComponent<engine::ecs::Transform2DComponent>(eid);
      const float plat_top = otf.position.y + obc->offset.y + obc->size.y;
      if (tf.position.y >= plat_top - 2.0f) {
        return true;
      }
    }
    return false;
  }

  void SpawnOrb() {
    if (orb_entities_.size() >= 20 || !registry_.IsAlive(player_)) {
      return;
    }
    const auto& ptf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    const float spawn_x = std::clamp(ptf.position.x + rng_.RangeFloat(-260.0f, 260.0f), 96.0f,
                                     (kMapWidth - 3) * kTileSize);
    const float spawn_y = rng_.RangeFloat(90.0f, 280.0f);

    const auto orb = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(orb).position = {spawn_x, spawn_y};
    auto& bc = registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(orb);
    bc.size = {16.0f, 16.0f};
    bc.is_trigger = true;
    orb_entities_.push_back(orb);
    ++shared_->spawned_orbs;
  }

  SharedSandboxState* shared_ = nullptr;
  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId camera_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId tilemap_entity_ = engine::ecs::kNullEntity;
  std::vector<engine::ecs::EntityId> prop_entities_;
  std::vector<engine::ecs::EntityId> orb_entities_;
  engine::renderer::draw2d::RenderQueue render_queue_;
  engine::debug::DebugDraw2D debug_draw_;
  engine::core::TimerManager timers_;
  engine::math::Random rng_{kDemoSeed};
  bool jump_queued_ = false;
};

class PauseOverlayScene : public engine::core::Scene {
 public:
  explicit PauseOverlayScene(SharedSandboxState* shared) : shared_(shared) {}

  void OnRender() override {
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(shared_->viewport_width,
                                                            shared_->viewport_height);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        {0.0f, 0.0f}, {shared_->viewport_width, shared_->viewport_height},
        engine::renderer::draw2d::Color(0.02f, 0.03f, 0.06f, 0.55f));
    const float bw = 380.0f;
    const float bh = 110.0f;
    const float bx = (shared_->viewport_width - bw) * 0.5f;
    const float by = (shared_->viewport_height - bh) * 0.5f;
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        {bx, by}, {bw, bh}, engine::renderer::draw2d::Color(0.10f, 0.14f, 0.22f, 0.92f));
    engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
        bx, by, bw, bh, engine::renderer::draw2d::Color::Cyan(), 2.0f);
    if (shared_->font) {
      shared_->font->DrawString("PAUSED (SceneManager Overlay)", {bx + 42.0f, by + 64.0f},
                                engine::renderer::draw2d::Color::Cyan());
      shared_->font->DrawString("Press P to PopScene() & Resume", {bx + 48.0f, by + 30.0f},
                                engine::renderer::draw2d::Color::White());
    }
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

 private:
  SharedSandboxState* shared_ = nullptr;
};

class GameplaySandboxApp : public engine::app::Application {
 public:
  explicit GameplaySandboxApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot(".");
    shared_.font =
        engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("jump", {KeyCode::W, KeyCode::Space, KeyCode::Up});
    Input::BindAction("toggle_debug", {KeyCode::F3});
    Input::BindAction("toggle_pause", {KeyCode::P});
    Input::BindAction("scale_down", {KeyCode::LeftBracket});
    Input::BindAction("scale_up", {KeyCode::RightBracket});
    Input::BindAction("reset", {KeyCode::R});

    auto& scenes = EnableSceneManager();
    scenes.RegisterScene("play", std::make_unique<PlayScene>(&shared_));
    scenes.RegisterScene("pause", std::make_unique<PauseOverlayScene>(&shared_));
    scenes.SwitchTo("play");

    std::cout << "Tech Demo (Tier 1 Gameplay Sandbox: DebugDraw2D, Scene Stack, Timers, Random, "
                 "kOneWay, Culling, Parallax & Y-Sort) started."
              << std::endl;
  }

  void OnUpdate(float) override {
    using engine::input::Input;
    if (GetWindow() != nullptr) {
      shared_.viewport_width = static_cast<float>(GetWindow()->GetWidth());
      shared_.viewport_height = static_cast<float>(GetWindow()->GetHeight());
    }

    if (Input::IsActionJustPressed("toggle_debug")) {
      shared_.debug_draw_enabled = !shared_.debug_draw_enabled;
    }

    auto* scenes = GetSceneManager();
    if (scenes != nullptr && Input::IsActionJustPressed("toggle_pause")) {
      if (scenes->GetCurrentSceneName() == "pause") {
        scenes->PopScene();
        shared_.paused = false;
      } else {
        scenes->PushScene("pause", {/*render_below=*/true, /*update_below=*/false});
        shared_.paused = true;
      }
    }

    if (Input::IsActionJustPressed("scale_down")) {
      scale_idx_ = std::max(0, scale_idx_ - 1);
      shared_.time_scale = kTimeScales[scale_idx_];
      SetTimeScale(shared_.time_scale);
    }
    if (Input::IsActionJustPressed("scale_up")) {
      scale_idx_ = std::min(2, scale_idx_ + 1);
      shared_.time_scale = kTimeScales[scale_idx_];
      SetTimeScale(shared_.time_scale);
    }

    if (scenes != nullptr && Input::IsActionJustPressed("reset")) {
      shared_.paused = false;
      scenes->SwitchTo("play");
    }
  }

  void OnRender(float width, float height) override {
    if (!shared_.font) {
      return;
    }
    std::ostringstream hud;
    hud << std::fixed << std::setprecision(2)
        << "[A/D] Move (drag) | [Space] Jump thru kOneWay | [F3] DebugDraw: "
        << (shared_.debug_draw_enabled ? "ON" : "OFF") << " | [P] PauseStack ("
        << shared_.pause_count << "/" << shared_.resume_count
        << ") | [[ / ]] Speed: " << shared_.time_scale << "x | [R] Reset Seed(" << kDemoSeed << ")";

    std::ostringstream stats;
    stats << "Visible Tile Cells (Culled): " << shared_.last_visible_tiles << "/"
          << (kMapWidth * kMapHeight) << " | Baked Colliders: " << shared_.total_collidable_tiles
          << " | Timer Orbs: " << shared_.collected_orbs << "/" << shared_.spawned_orbs;

    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);
    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        {10.0f, height - 58.0f}, {width - 20.0f, 50.0f},
        engine::renderer::draw2d::Color(0.05f, 0.07f, 0.11f, 0.78f));
    shared_.font->DrawString(hud.str(), {18.0f, height - 26.0f},
                             engine::renderer::draw2d::Color::White());
    shared_.font->DrawString(stats.str(), {18.0f, height - 48.0f},
                             engine::renderer::draw2d::Color::Cyan());
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    shared_.font.reset();
  }

 private:
  static constexpr float kTimeScales[3] = {0.25f, 1.0f, 2.0f};
  int scale_idx_ = 1;
  SharedSandboxState shared_;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tech Demo - Tier 1 Gameplay Sandbox";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  GameplaySandboxApp app(std::move(config));
  return app.Run();
}
