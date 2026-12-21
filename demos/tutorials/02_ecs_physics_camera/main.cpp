#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

namespace {

constexpr std::uint32_t kLayerWorld = 0x01u;
constexpr std::uint32_t kLayerPlayer = 0x02u;
constexpr std::uint32_t kLayerGem = 0x04u;

class EcsPhysicsCameraTutorial : public engine::app::Application {
 public:
  explicit EcsPhysicsCameraTutorial(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot(".");
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    engine::physics::ResetPhysicsContacts(registry_);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("down", {KeyCode::S, KeyCode::Down});

    // Player entity
    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Player");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(200.0f, 200.0f));
    registry_.AddComponent<engine::ecs::SpriteComponent>(
        player_, engine::math::Vector2(36.0f, 36.0f), engine::renderer::draw2d::Color::Cyan());
    registry_.AddComponent<engine::ecs::RigidBody2DComponent>(player_);
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        player_, engine::math::Vector2(36.0f, 36.0f), engine::math::Vector2(0.0f, 0.0f), false,
        kLayerPlayer, kLayerWorld | kLayerGem);

    // Solid arena walls
    AddWall("WallBottom", 0.0f, 0.0f, 1280.0f, 40.0f);
    AddWall("WallTop", 0.0f, 860.0f, 1280.0f, 40.0f);
    AddWall("WallLeft", 0.0f, 40.0f, 40.0f, 820.0f);
    AddWall("WallRight", 1240.0f, 40.0f, 40.0f, 820.0f);
    AddWall("PillarCenter", 560.0f, 360.0f, 160.0f, 120.0f);

    // Collectible trigger gems
    AddGem("Gem1", 420.0f, 260.0f);
    AddGem("Gem2", 860.0f, 480.0f);
    AddGem("Gem3", 640.0f, 680.0f);

    // Camera2D entity tracking the player within world bounds
    camera_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(camera_, "MainCamera");
    auto& cam = registry_.AddComponent<engine::ecs::Camera2DComponent>(camera_);
    cam.position = {480.0f, 270.0f};
    cam.target = player_;
    cam.follow_smoothing = 6.0f;
    cam.deadzone = {48.0f, 32.0f};
    cam.clamp_to_bounds = true;
    cam.bounds_min = {0.0f, 0.0f};
    cam.bounds_max = {1280.0f, 900.0f};

    // React to trigger_enter events via EntityEvents (payload holds the other EntityId).
    registry_.Events().Subscribe(player_, "trigger_enter", [this](engine::ecs::EntityEvent& ev) {
      if (ev.payload.empty()) {
        return;
      }
      const auto other = static_cast<engine::ecs::EntityId>(std::stoull(ev.payload));
      if (registry_.IsAlive(other)) {
        registry_.QueueDestroy(other);
        ++gems_collected_;
        if (auto* cam = registry_.TryGetComponent<engine::ecs::Camera2DComponent>(camera_)) {
          cam->AddTrauma(0.55f);
        }
      }
    });

    std::cout << "Tutorial 02 (ECS + Physics2D + Camera2D) started." << std::endl;
  }

  void OnUpdate(float dt) override {
    stats_.Update(dt);

    if (auto* rb = registry_.TryGetComponent<engine::ecs::RigidBody2DComponent>(player_)) {
      const float speed = 260.0f;
      rb->velocity = {0.0f, 0.0f};
      if (engine::input::Input::IsActionPressed("left")) {
        rb->velocity.x -= speed;
      }
      if (engine::input::Input::IsActionPressed("right")) {
        rb->velocity.x += speed;
      }
      if (engine::input::Input::IsActionPressed("up")) {
        rb->velocity.y += speed;
      }
      if (engine::input::Input::IsActionPressed("down")) {
        rb->velocity.y -= speed;
      }
    }

    engine::physics::StepPhysics2D(registry_, dt);
    registry_.FlushDestroyed();
    engine::ecs::Camera2DSystem::Update(registry_, dt);
  }

  void OnRender(float width, float height) override {
    auto* cam = registry_.TryGetComponent<engine::ecs::Camera2DComponent>(camera_);
    if (!cam) {
      return;
    }
    cam->viewport_width = width;
    cam->viewport_height = height;

    const auto view_proj = engine::ecs::Camera2DSystem::GetViewProjection(*cam);
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);

    // Subtle world grid so camera movement is clear
    const engine::renderer::draw2d::Color grid_col(0.14f, 0.17f, 0.24f, 1.0f);
    for (float x = 0.0f; x <= 1280.0f; x += 80.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine(x, 0.0f, x, 900.0f, grid_col, 1.0f);
    }
    for (float y = 0.0f; y <= 900.0f; y += 80.0f) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawLine(0.0f, y, 1280.0f, y, grid_col, 1.0f);
    }

    registry_.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
        [](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
           const engine::ecs::SpriteComponent& sp) {
          engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(tf.position, sp.size, sp.color);
        });

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

    // Screen-space HUD + StatsOverlay
    if (font_ && font_->GetAtlasTexture()) {
      engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height, false);
      font_->DrawString("Tutorial 02: ECS + Physics2D Triggers + Camera2D | Gems: " +
                            std::to_string(gems_collected_) + "/3",
                        {16.0f, height - 30.0f}, engine::renderer::draw2d::Color::White());
      font_->DrawString("WASD / Arrows: Move around arena & collect gold triggers", {16.0f, 18.0f},
                        engine::renderer::draw2d::Color::LightGray());
      engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
      stats_.Render(width, height, font_);
    }
  }

  void OnShutdown() override {
    engine::physics::ResetPhysicsContacts(registry_);
    font_.reset();
  }

 private:
  void AddWall(const std::string& tag, float x, float y, float w, float h) {
    const auto e = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(e, tag);
    registry_.AddComponent<engine::ecs::Transform2DComponent>(e, engine::math::Vector2(x, y));
    registry_.AddComponent<engine::ecs::SpriteComponent>(
        e, engine::math::Vector2(w, h), engine::renderer::draw2d::Color(0.28f, 0.33f, 0.42f, 1.0f));
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(e, engine::math::Vector2(w, h),
                                                                engine::math::Vector2(0.0f, 0.0f),
                                                                false, kLayerWorld, kLayerPlayer);
  }

  void AddGem(const std::string& tag, float x, float y) {
    const auto e = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(e, tag);
    registry_.AddComponent<engine::ecs::Transform2DComponent>(e, engine::math::Vector2(x, y));
    registry_.AddComponent<engine::ecs::SpriteComponent>(
        e, engine::math::Vector2(24.0f, 24.0f),
        engine::renderer::draw2d::Color(1.0f, 0.85f, 0.2f, 1.0f));
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        e, engine::math::Vector2(24.0f, 24.0f), engine::math::Vector2(0.0f, 0.0f), true, kLayerGem,
        kLayerPlayer);
  }

  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId camera_ = engine::ecs::kNullEntity;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  engine::debug::StatsOverlay stats_;
  int gems_collected_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tutorial 02 - ECS, Physics2D & Camera2D";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  EcsPhysicsCameraTutorial app(std::move(config));
  return app.Run();
}
