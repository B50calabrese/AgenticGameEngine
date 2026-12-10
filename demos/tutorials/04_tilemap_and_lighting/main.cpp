#include "engine/engine.h"
#include "engine/renderer/font.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int kTileFloor = 0;
constexpr int kTileWall = 1;
constexpr int kTileWater = 2;

class TilemapLightingTutorial : public engine::core::Application {
 public:
  explicit TilemapLightingTutorial(engine::core::AppConfig config)
      : engine::core::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::core::AssetManager::SetAssetRoot(".");
    font_ = engine::core::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    engine::physics::ResetPhysicsContacts(registry_);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("toggle_colliders", {KeyCode::C});
    Input::BindAction("toggle_lighting", {KeyCode::L});

    BuildTilemap();

    // Bake greedy merged AABBs from all solid tiles and register ECS wall colliders.
    baked_colliders_ = engine::renderer::TilemapSystem::BakeMergedColliders(tilemap_);
    for (const auto& box : baked_colliders_) {
      const auto wall = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          wall, engine::math::Vector2(box.x, box.y));
      registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
          wall, engine::math::Vector2(box.width, box.height));
    }

    // Player entity with an attached warm torch PointLight2DComponent.
    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Explorer");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(144.0f, 144.0f));
    registry_.AddComponent<engine::ecs::RigidBody2DComponent>(player_);
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        player_, engine::math::Vector2(30.0f, 30.0f));
    auto& torch = registry_.AddComponent<engine::renderer::PointLight2DComponent>(player_);
    torch.offset = {15.0f, 15.0f};
    torch.color = engine::renderer::Color(1.0f, 0.78f, 0.42f, 1.0f);
    torch.radius = 240.0f;
    torch.intensity = 1.25f;
    torch.falloff = 1.8f;

    // Stationary cyan crystal light on the east side of the room.
    const auto crystal = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        crystal, engine::math::Vector2(744.0f, 360.0f));
    auto& crystal_light = registry_.AddComponent<engine::renderer::PointLight2DComponent>(crystal);
    crystal_light.color = engine::renderer::Color(0.30f, 0.85f, 1.0f, 1.0f);
    crystal_light.radius = 200.0f;
    crystal_light.intensity = 1.15f;
    crystal_light.falloff = 2.0f;

    light_renderer_.Initialize(GetConfig().width, GetConfig().height);
    light_renderer_.SetAmbientColor(engine::renderer::Color(0.22f, 0.24f, 0.34f, 1.0f));

    std::cout << "Tutorial 04 (Tilemap + Baked Colliders + 2D Lighting) started. Solid tiles: "
              << solid_tile_count_ << " -> Baked colliders: " << baked_colliders_.size()
              << std::endl;
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;

    if (Input::IsActionJustPressed("toggle_colliders")) {
      show_colliders_ = !show_colliders_;
    }
    if (Input::IsActionJustPressed("toggle_lighting")) {
      lighting_enabled_ = !lighting_enabled_;
    }

    if (auto* rb = registry_.TryGetComponent<engine::ecs::RigidBody2DComponent>(player_)) {
      const float speed = 220.0f;
      rb->velocity = {0.0f, 0.0f};
      if (Input::IsActionPressed("left")) {
        rb->velocity.x -= speed;
      }
      if (Input::IsActionPressed("right")) {
        rb->velocity.x += speed;
      }
      if (Input::IsActionPressed("up")) {
        rb->velocity.y += speed;
      }
      if (Input::IsActionPressed("down")) {
        rb->velocity.y -= speed;
      }
    }

    engine::physics::StepPhysics2D(registry_, dt);
  }

  void OnRender(float width, float height) override {
    const auto w = static_cast<std::uint32_t>(width);
    const auto h = static_cast<std::uint32_t>(height);
    if (w == 0 || h == 0) {
      return;
    }

    const auto view_proj =
        engine::math::Matrix4::Orthographic(0.0f, width, 0.0f, height, -1.0f, 1.0f);

    if (lighting_enabled_) {
      light_renderer_.Resize(w, h);
      light_renderer_.RenderLightmap(view_proj, registry_);
    }

    engine::renderer::RenderCommand::SetViewport(0, 0, w, h);
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
    engine::renderer::TilemapSystem::Render(tilemap_);

    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(player_)) {
      engine::renderer::PrimitiveRenderer::DrawQuad(
          tf->position, {30.0f, 30.0f}, engine::renderer::Color(0.95f, 0.85f, 0.35f, 1.0f));
    }
    engine::renderer::PrimitiveRenderer::EndBatch();

    if (lighting_enabled_) {
      light_renderer_.CompositeMultiply(width, height);
    }

    // Draw collider debug outlines & HUD after lighting so they stay crisp.
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
    if (show_colliders_) {
      for (const auto& box : baked_colliders_) {
        engine::renderer::PrimitiveRenderer::DrawRectOutline(
            box.x + 1.0f, box.y + 1.0f, box.width - 2.0f, box.height - 2.0f,
            engine::renderer::Color::Green(), 2.0f);
      }
    }
    if (font_ && font_->GetAtlasTexture()) {
      font_->DrawString("Tutorial 04: Tilemap + Greedy Colliders (" +
                            std::to_string(solid_tile_count_) + " tiles -> " +
                            std::to_string(baked_colliders_.size()) + " boxes)",
                        {16.0f, height - 28.0f}, engine::renderer::Color::White());
      font_->DrawString("WASD: Move | C: Toggle Baked Colliders | L: Toggle 2D Lighting",
                        {16.0f, 14.0f}, engine::renderer::Color::White());
    }
    engine::renderer::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    light_renderer_.Shutdown();
    engine::physics::ResetPhysicsContacts(registry_);
    font_.reset();
  }

 private:
  void BuildTilemap() {
    tilemap_.tile_size = 48.0f;
    tilemap_.Resize(20, 11, kTileFloor);
    tilemap_.solid_tiles.insert(kTileWall);
    tilemap_.tile_colors[kTileFloor] = engine::renderer::Color(0.20f, 0.23f, 0.29f, 1.0f);
    tilemap_.tile_colors[kTileWall] = engine::renderer::Color(0.45f, 0.48f, 0.56f, 1.0f);
    tilemap_.tile_colors[kTileWater] = engine::renderer::Color(0.16f, 0.42f, 0.68f, 1.0f);

    // Outer boundary walls
    for (int x = 0; x < tilemap_.width; ++x) {
      tilemap_.SetTile(x, 0, kTileWall);
      tilemap_.SetTile(x, tilemap_.height - 1, kTileWall);
    }
    for (int y = 0; y < tilemap_.height; ++y) {
      tilemap_.SetTile(0, y, kTileWall);
      tilemap_.SetTile(tilemap_.width - 1, y, kTileWall);
    }

    // Interior stone pillars & L-shaped divider
    for (int y = 3; y <= 6; ++y) {
      tilemap_.SetTile(6, y, kTileWall);
      tilemap_.SetTile(7, y, kTileWall);
    }
    for (int x = 11; x <= 14; ++x) {
      tilemap_.SetTile(x, 4, kTileWall);
    }
    tilemap_.SetTile(14, 5, kTileWall);
    tilemap_.SetTile(14, 6, kTileWall);

    // Decorative non-solid water channel
    for (int y = 2; y <= 4; ++y) {
      tilemap_.SetTile(16, y, kTileWater);
      tilemap_.SetTile(17, y, kTileWater);
    }

    solid_tile_count_ = 0;
    for (int y = 0; y < tilemap_.height; ++y) {
      for (int x = 0; x < tilemap_.width; ++x) {
        if (tilemap_.IsSolid(x, y)) {
          ++solid_tile_count_;
        }
      }
    }
  }

  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::renderer::TilemapComponent tilemap_;
  std::vector<engine::renderer::TileColliderRect> baked_colliders_;
  engine::renderer::LightRenderer2D light_renderer_;
  std::shared_ptr<engine::renderer::Font> font_;
  int solid_tile_count_ = 0;
  bool show_colliders_ = true;
  bool lighting_enabled_ = true;
};

}  // namespace

int main(int argc, char** argv) {
  engine::core::AppConfig config;
  config.title = "Tutorial 04 - Tilemap, Greedy Colliders & 2D Lighting";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::core::Application::ParseMaxFrames(argc, argv);

  TilemapLightingTutorial app(std::move(config));
  return app.Run();
}
