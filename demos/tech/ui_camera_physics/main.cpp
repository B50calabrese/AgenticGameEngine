#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

#include "../../common/demo_assets.h"

namespace {

constexpr std::uint32_t kLayerSolid = 0x01u;
constexpr std::uint32_t kLayerGhost = 0x02u;
constexpr std::uint32_t kLayerTrigger = 0x04u;
constexpr std::uint32_t kLayerPickup = 0x08u;

class Milestone13App : public engine::app::Application {
 public:
  explicit Milestone13App(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 16);
    nine_slice_tex_ = demo_assets::CreateNineSliceFrameTexture();

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("shake", {KeyCode::Space});
    Input::BindAction("focus_next", {KeyCode::Tab});
    Input::BindAction("activate", {KeyCode::Enter});

    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Hero");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(420.0f, 480.0f));
    registry_.AddComponent<engine::ecs::RigidBody2DComponent>(
        player_, engine::math::Vector2(0.0f, 0.0f), 0.0f, 0.0f, false);
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        player_, engine::math::Vector2(36.0f, 36.0f), engine::math::Vector2(0.0f, 0.0f), false,
        kLayerSolid, kLayerSolid | kLayerTrigger | kLayerPickup);

    auto add_box = [&](const std::string& tag, float x, float y, float w, float h, bool is_trigger,
                       std::uint32_t layer, std::uint32_t mask) {
      const auto e = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::TagComponent>(e, tag);
      registry_.AddComponent<engine::ecs::Transform2DComponent>(e, engine::math::Vector2(x, y));
      registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(e, engine::math::Vector2(w, h),
                                                                  engine::math::Vector2(0.0f, 0.0f),
                                                                  is_trigger, layer, mask);
      return e;
    };

    add_box("WallBottom", 0.0f, 0.0f, 1600.0f, 32.0f, false, kLayerSolid, 0xFFu);
    add_box("WallTop", 0.0f, 968.0f, 1600.0f, 32.0f, false, kLayerSolid, 0xFFu);
    add_box("WallLeft", 0.0f, 32.0f, 32.0f, 936.0f, false, kLayerSolid, 0xFFu);
    add_box("WallRight", 1568.0f, 32.0f, 32.0f, 936.0f, false, kLayerSolid, 0xFFu);
    add_box("PillarA", 650.0f, 340.0f, 80.0f, 220.0f, false, kLayerSolid, 0xFFu);
    add_box("PillarB", 1050.0f, 480.0f, 140.0f, 90.0f, false, kLayerSolid, 0xFFu);
    add_box("GhostBarrier", 860.0f, 260.0f, 36.0f, 420.0f, false, kLayerGhost, 0xFFu);
    add_box("HealingZone", 200.0f, 380.0f, 150.0f, 150.0f, true, kLayerTrigger, kLayerSolid);
    add_box("Crystal1", 560.0f, 610.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);
    add_box("Crystal2", 950.0f, 400.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);
    add_box("Crystal3", 1220.0f, 650.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);

    cam_entity_ = registry_.CreateEntity();
    auto& cam = registry_.AddComponent<engine::ecs::Camera2DComponent>(cam_entity_);
    cam.position = {420.0f, 480.0f};
    cam.viewport_width = static_cast<float>(GetWindow()->GetWidth());
    cam.viewport_height = static_cast<float>(GetWindow()->GetHeight());
    cam.target = player_;
    cam.follow_smoothing = 7.0f;
    cam.deadzone = {65.0f, 45.0f};
    cam.clamp_to_bounds = true;
    cam.bounds_min = {0.0f, 0.0f};
    cam.bounds_max = {1600.0f, 1000.0f};
    cam.zoom = 1.0f;

    push_event("Move with WASD, aim laser with mouse, SPACE for camera shake!");
    registry_.Events().Subscribe(player_, "trigger_enter", [&](engine::ecs::EntityEvent& ev) {
      in_heal_zone_ = true;
      push_event("trigger_enter (entity #" + ev.payload + ")");
    });
    registry_.Events().Subscribe(player_, "trigger_exit", [&](engine::ecs::EntityEvent& ev) {
      in_heal_zone_ = false;
      push_event("trigger_exit (entity #" + ev.payload + ")");
    });
    registry_.Events().Subscribe(player_, "collision_enter", [&](engine::ecs::EntityEvent& ev) {
      push_event("collision_enter (entity #" + ev.payload + ")");
    });
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;
    if (Input::IsActionJustPressed("focus_next")) {
      ui_.FocusNext();
    }
    if (Input::IsActionJustPressed("activate")) {
      ui_.ActivateFocused();
    }

    auto& cam = registry_.GetComponent<engine::ecs::Camera2DComponent>(cam_entity_);
    cam.viewport_width = static_cast<float>(GetWindow()->GetWidth());
    cam.viewport_height = static_cast<float>(GetWindow()->GetHeight());
    if (Input::IsActionJustPressed("shake")) {
      cam.AddTrauma(0.85f);
    }

    auto& rb = registry_.GetComponent<engine::ecs::RigidBody2DComponent>(player_);
    if (ui_.GetFocusedId() != "name_input") {
      float vx = 0.0f;
      float vy = 0.0f;
      if (Input::IsActionPressed("left"))
        vx -= 260.0f;
      if (Input::IsActionPressed("right"))
        vx += 260.0f;
      if (Input::IsActionPressed("up"))
        vy += 260.0f;
      if (Input::IsActionPressed("down"))
        vy -= 260.0f;
      rb.velocity = {vx, vy};
    } else {
      rb.velocity = {0.0f, 0.0f};
    }

    auto& pcol = registry_.GetComponent<engine::ecs::BoxCollider2DComponent>(player_);
    pcol.mask = kLayerSolid | kLayerTrigger | kLayerPickup | (pass_ghost_wall_ ? 0u : kLayerGhost);

    engine::physics::StepPhysics2D(registry_, dt);
    engine::ecs::Camera2DSystem::Update(registry_, dt);

    if (in_heal_zone_) {
      hero_hp_ = std::min(1.0f, hero_hp_ + 0.25f * dt);
    }
    ++frame_count_;
  }

  void OnRender(float w, float h) override {
    auto& cam = registry_.GetComponent<engine::ecs::Camera2DComponent>(cam_entity_);
    const auto& ptf = registry_.GetComponent<engine::ecs::Transform2DComponent>(player_);
    const engine::math::Vector2 player_center(ptf.position.x + 18.0f, ptf.position.y + 18.0f);
    const auto screen_mouse = engine::input::Input::GetMousePositionBottomLeft(h);
    const auto world_mouse = engine::ecs::Camera2DSystem::ScreenToWorld(cam, screen_mouse);
    const engine::math::Vector2 ray_dir(world_mouse.x - player_center.x,
                                        world_mouse.y - player_center.y);
    const auto ray_hit = engine::physics::Raycast2D(registry_, player_center, ray_dir, 420.0f,
                                                    kLayerSolid | kLayerGhost, player_);
    const auto nearby_pickups =
        engine::physics::OverlapCircle(registry_, player_center, 130.0f, kLayerPickup);

    // Pass 1: World space
    engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(
        engine::ecs::Camera2DSystem::GetViewProjection(cam));

    for (float gx = 0.0f; gx <= 1600.0f; gx += 100.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine(
          {gx, 0.0f}, {gx, 1000.0f}, engine::renderer::draw2d::Color(0.14f, 0.17f, 0.24f, 0.6f),
          1.0f);
    }
    for (float gy = 0.0f; gy <= 1000.0f; gy += 100.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine(
          {0.0f, gy}, {1600.0f, gy}, engine::renderer::draw2d::Color(0.14f, 0.17f, 0.24f, 0.6f),
          1.0f);
    }

    registry_.GetView<engine::ecs::Transform2DComponent, engine::ecs::BoxCollider2DComponent>()
        .Each([&](engine::ecs::EntityId eid, const engine::ecs::Transform2DComponent& tf,
                  const engine::ecs::BoxCollider2DComponent& bc) {
          if (eid == player_)
            return;
          engine::renderer::draw2d::Color col(0.28f, 0.34f, 0.45f, 1.0f);
          if (bc.layer == kLayerGhost) {
            col = pass_ghost_wall_ ? engine::renderer::draw2d::Color(0.45f, 0.35f, 0.85f, 0.38f)
                                   : engine::renderer::draw2d::Color(0.65f, 0.30f, 0.95f, 0.92f);
          } else if (bc.layer == kLayerTrigger) {
            col = in_heal_zone_ ? engine::renderer::draw2d::Color(0.20f, 0.85f, 0.45f, 0.42f)
                                : engine::renderer::draw2d::Color(0.20f, 0.65f, 0.40f, 0.22f);
          } else if (bc.layer == kLayerPickup) {
            const bool detected = std::find(nearby_pickups.begin(), nearby_pickups.end(), eid) !=
                                  nearby_pickups.end();
            col = detected ? engine::renderer::draw2d::Color(1.0f, 0.92f, 0.25f, 1.0f)
                           : engine::renderer::draw2d::Color(0.25f, 0.65f, 0.85f, 0.85f);
          }
          engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
              tf.position.x + bc.offset.x, tf.position.y + bc.offset.y, bc.size.x, bc.size.y, col);
        });

    engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
        player_center, 130.0f, engine::renderer::draw2d::Color(0.25f, 0.85f, 1.0f, 0.10f));

    const float rlen = std::sqrt(ray_dir.x * ray_dir.x + ray_dir.y * ray_dir.y);
    const engine::math::Vector2 ray_end =
        ray_hit.hit
            ? ray_hit.point
            : (rlen > 1e-4f ? engine::math::Vector2(player_center.x + (ray_dir.x / rlen) * 420.0f,
                                                    player_center.y + (ray_dir.y / rlen) * 420.0f)
                            : player_center);
    engine::renderer::draw2d::PrimitiveRenderer::DrawLine(
        player_center, ray_end,
        ray_hit.hit ? engine::renderer::draw2d::Color(1.0f, 0.30f, 0.25f, 0.95f)
                    : engine::renderer::draw2d::Color(0.35f, 0.90f, 1.0f, 0.7f),
        2.5f);
    if (ray_hit.hit) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
          ray_hit.point, 6.0f, engine::renderer::draw2d::Color(1.0f, 0.9f, 0.2f, 1.0f));
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine(
          ray_hit.point,
          {ray_hit.point.x + ray_hit.normal.x * 24.0f, ray_hit.point.y + ray_hit.normal.y * 24.0f},
          engine::renderer::draw2d::Color(0.2f, 1.0f, 0.4f, 1.0f), 2.5f);
    }

    engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
        ptf.position.x, ptf.position.y, 36.0f, 36.0f,
        engine::renderer::draw2d::Color(0.20f, 0.88f, 0.98f, 1.0f));
    engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
        cam.position.x - cam.deadzone.x, cam.position.y - cam.deadzone.y, cam.deadzone.x * 2.0f,
        cam.deadzone.y * 2.0f, engine::renderer::draw2d::Color(1.0f, 0.85f, 0.25f, 0.35f), 1.5f);
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

    // Pass 2: Screen-space Anchored UI
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(w, h);
    ui_.BeginFrame(GetVirtualMousePosition());

    const engine::ui::Rect viewport{0.0f, 0.0f, w, h};
    const auto top_left = engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::TopLeft,
                                                          {310.0f, 138.0f}, {0, 0}, 14.0f);
    ui_.NineSlicePanel(top_left, nine_slice_tex_, {6, 6, 6, 6});
    ui_.Label(player_name_ + "  (M13 UI/Physics/Camera)", {top_left.x + 14.0f, top_left.y + 108.0f},
              font_, engine::renderer::draw2d::Color(0.35f, 0.92f, 1.0f, 1.0f));
    ui_.ProgressBar({top_left.x + 14.0f, top_left.y + 76.0f, 280.0f, 20.0f}, hero_hp_);
    ui_.Label("OverlapCircle Pickups: " + std::to_string(nearby_pickups.size()) +
                  " | Ray: " + (ray_hit.hit ? "HIT" : "MISS"),
              {top_left.x + 14.0f, top_left.y + 44.0f}, font_);
    ui_.Label("[SPACE] Shake | [TAB/ENTER] UI Focus", {top_left.x + 14.0f, top_left.y + 16.0f},
              font_, engine::renderer::draw2d::Color(1.0f, 0.82f, 0.35f, 1.0f));

    const auto top_right = engine::ui::ComputeAnchoredRect(viewport, engine::ui::Anchor::TopRight,
                                                           {270.0f, 176.0f}, {0, 0}, 14.0f);
    ui_.NineSlicePanel(top_right, nine_slice_tex_, {6, 6, 6, 6});
    ui_.Slider("zoom_slider", {top_right.x + 14.0f, top_right.y + 132.0f, 242.0f, 26.0f}, &cam.zoom,
               0.6f, 2.0f, "Zoom", font_);
    ui_.Toggle("ghost_toggle", {top_right.x + 14.0f, top_right.y + 94.0f, 242.0f, 28.0f},
               &pass_ghost_wall_, "Pass Ghost", font_);
    ui_.TextInput("name_input", {top_right.x + 14.0f, top_right.y + 54.0f, 242.0f, 28.0f},
                  &player_name_, 16, font_);
    if (ui_.Button("shake_btn", {top_right.x + 14.0f, top_right.y + 14.0f, 242.0f, 28.0f},
                   "Trigger Camera Shake", font_)) {
      cam.AddTrauma(0.9f);
    }

    const auto bottom_bar = engine::ui::ComputeAnchoredRect(
        viewport, engine::ui::Anchor::BottomCenter, {560.0f, 92.0f}, {0, 0}, 12.0f);
    ui_.NineSlicePanel(bottom_bar, nine_slice_tex_, {6, 6, 6, 6});
    float ly = bottom_bar.y + 68.0f;
    for (auto it = event_log_.rbegin(); it != event_log_.rend(); ++it) {
      ui_.Label(*it, {bottom_bar.x + 14.0f, ly}, font_);
      ly -= 18.0f;
    }

    ui_.EndFrame();
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    engine::physics::ResetPhysicsContacts(registry_);
    nine_slice_tex_.reset();
    font_.reset();
    std::cout << "Milestone 13 demo completed (" << frame_count_ << " frames)." << std::endl;
  }

 private:
  void push_event(const std::string& msg) {
    event_log_.push_back(msg);
    while (event_log_.size() > 4) {
      event_log_.pop_front();
    }
  }

  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId cam_entity_ = engine::ecs::kNullEntity;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  std::shared_ptr<engine::renderer::hal::Texture2D> nine_slice_tex_;
  engine::ui::UIContext ui_;
  std::deque<std::string> event_log_;
  float hero_hp_ = 0.65f;
  bool pass_ghost_wall_ = true;
  bool in_heal_zone_ = false;
  std::string player_name_ = "Hero";
  int frame_count_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig cfg;
  cfg.title = "Agentic Game Engine - Milestone 13 UI, Physics & Camera2D Demo";
  cfg.width = 1024;
  cfg.height = 640;
  cfg.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);
  Milestone13App app(cfg);
  return app.Run();
}
