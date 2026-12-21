#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

namespace {

constexpr int kTileFloor = 0;
constexpr int kTileWallBase = 1;
constexpr int kTileWater = 2;

class TilemapLightingTutorial : public engine::app::Application {
 public:
  explicit TilemapLightingTutorial(engine::app::AppConfig config)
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
    Input::BindAction("toggle_colliders", {KeyCode::C});
    Input::BindAction("toggle_lighting", {KeyCode::L});

    BuildTilemapEntity();

    // Player entity with an attached warm torch PointLight2DComponent.
    player_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(player_, "Explorer");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        player_, engine::math::Vector2(144.0f, 144.0f));
    registry_.AddComponent<engine::ecs::RigidBody2DComponent>(player_);
    registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        player_, engine::math::Vector2(30.0f, 30.0f));
    auto& torch = registry_.AddComponent<engine::ecs::PointLight2DComponent>(player_);
    torch.offset = {15.0f, 15.0f};
    torch.color = engine::renderer::draw2d::Color(1.0f, 0.78f, 0.42f, 1.0f);
    torch.radius = 240.0f;
    torch.intensity = 1.25f;
    torch.falloff = 1.8f;

    // Stationary cyan crystal light on the east side of the room.
    const auto crystal = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        crystal, engine::math::Vector2(744.0f, 360.0f));
    auto& crystal_light = registry_.AddComponent<engine::ecs::PointLight2DComponent>(crystal);
    crystal_light.color = engine::renderer::draw2d::Color(0.30f, 0.85f, 1.0f, 1.0f);
    crystal_light.radius = 200.0f;
    crystal_light.intensity = 1.15f;
    crystal_light.falloff = 2.0f;

    light_renderer_.Initialize(GetConfig().width, GetConfig().height);
    light_renderer_.SetAmbientColor(engine::renderer::draw2d::Color(0.22f, 0.24f, 0.34f, 1.0f));

    std::cout << "Tutorial 04 (Lua Tileset + Autotiling + ECS Colliders + 2D Lighting) started. "
              << "Solid tiles: " << solid_tile_count_
              << " -> Baked colliders: " << baked_collider_count_ << std::endl;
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
      engine::ecs::Lighting2DSystem::RenderLightmap(light_renderer_, view_proj, registry_);
    }

    engine::renderer::hal::RenderCommand::SetViewport(0, 0, w, h);
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
    engine::ecs::TilemapSystem::Render(registry_);

    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(player_)) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          tf->position, {30.0f, 30.0f}, engine::renderer::draw2d::Color(0.95f, 0.85f, 0.35f, 1.0f));
    }
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();

    if (lighting_enabled_) {
      light_renderer_.CompositeMultiply(width, height);
    }

    // Draw collider debug outlines & HUD after lighting so they stay crisp.
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
    if (show_colliders_) {
      if (const auto* tm =
              registry_.TryGetComponent<engine::ecs::TilemapComponent>(tilemap_entity_)) {
        for (const auto col_ent : tm->baked_collider_entities) {
          const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(col_ent);
          const auto* bc = registry_.TryGetComponent<engine::ecs::BoxCollider2DComponent>(col_ent);
          if (tf != nullptr && bc != nullptr) {
            engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
                tf->position.x + 1.0f, tf->position.y + 1.0f, bc->size.x - 2.0f, bc->size.y - 2.0f,
                engine::renderer::draw2d::Color::Green(), 2.0f);
          }
        }
      }
    }
    if (font_ && font_->GetAtlasTexture()) {
      font_->DrawString("Tutorial 04: Lua Tileset + Autotiling (" +
                            std::to_string(solid_tile_count_) + " solid -> " +
                            std::to_string(baked_collider_count_) + " boxes)",
                        {16.0f, height - 28.0f}, engine::renderer::draw2d::Color::White());
      font_->DrawString("WASD: Move | C: Toggle Baked Colliders | L: Toggle 2D Lighting",
                        {16.0f, 14.0f}, engine::renderer::draw2d::Color::White());
    }
    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    light_renderer_.Shutdown();
    engine::physics::ResetPhysicsContacts(registry_);
    font_.reset();
  }

 private:
  void BuildTilemapEntity() {
    engine::renderer::tilemap::TilesetLoadOptions load_opts;
    load_opts.load_texture = false;

    std::string load_error;
    if (!engine::renderer::tilemap::TilesetLoader::LoadFromFile(
            "demos/tutorials/04_tilemap_and_lighting/dungeon_tileset.lua", &tileset_, &load_error,
            load_opts)) {
      std::cerr << "Failed to load dungeon_tileset.lua: " << load_error << std::endl;
      tileset_.tile_size = 48.0f;
      tileset_.SetMetadata(kTileWallBase, {"wall", true});
    }

    tilemap_entity_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::Transform2DComponent>(tilemap_entity_,
                                                              engine::math::Vector2(0.0f, 0.0f));
    auto& tm = registry_.AddComponent<engine::ecs::TilemapComponent>(tilemap_entity_);
    tm.map.Resize(20, 11, kTileFloor);
    tm.map.ApplyTileset(tileset_);

    // Outer boundary walls
    for (int x = 0; x < tm.map.width; ++x) {
      tm.map.SetTile(x, 0, kTileWallBase);
      tm.map.SetTile(x, tm.map.height - 1, kTileWallBase);
    }
    for (int y = 0; y < tm.map.height; ++y) {
      tm.map.SetTile(0, y, kTileWallBase);
      tm.map.SetTile(tm.map.width - 1, y, kTileWallBase);
    }

    // Interior stone pillars & L-shaped divider (plus an isolated 1x1 pillar at (4, 8))
    for (int y = 3; y <= 6; ++y) {
      tm.map.SetTile(6, y, kTileWallBase);
      tm.map.SetTile(7, y, kTileWallBase);
    }
    for (int x = 11; x <= 14; ++x) {
      tm.map.SetTile(x, 4, kTileWallBase);
    }
    tm.map.SetTile(14, 5, kTileWallBase);
    tm.map.SetTile(14, 6, kTileWallBase);
    tm.map.SetTile(4, 8, kTileWallBase);

    // Decorative non-solid water channel
    for (int y = 2; y <= 4; ++y) {
      tm.map.SetTile(16, y, kTileWater);
      tm.map.SetTile(17, y, kTileWater);
    }

    // Resolve 4-bit cardinal wall variants from Lua autotile rules, then bake ECS colliders.
    engine::renderer::tilemap::ApplyAutotiling(&tm.map, tileset_);
    baked_collider_count_ = engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);

    solid_tile_count_ = 0;
    for (int y = 0; y < tm.map.height; ++y) {
      for (int x = 0; x < tm.map.width; ++x) {
        if (tm.map.IsSolid(x, y)) {
          ++solid_tile_count_;
        }
      }
    }
  }

  engine::ecs::Registry registry_;
  engine::ecs::EntityId player_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId tilemap_entity_ = engine::ecs::kNullEntity;
  engine::renderer::tilemap::Tileset tileset_;
  engine::renderer::effects::LightRenderer2D light_renderer_;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  int solid_tile_count_ = 0;
  std::size_t baked_collider_count_ = 0;
  bool show_colliders_ = true;
  bool lighting_enabled_ = true;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tutorial 04 - Lua Tileset, Autotiling & 2D Lighting";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  TilemapLightingTutorial app(std::move(config));
  return app.Run();
}
