#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

namespace {

constexpr int kTileFloor = 0;
constexpr int kTileWallBase = 1;
constexpr int kTileHazardTrigger = 2;
constexpr int kTileCanopy = 7;

class SpritesTilemapsTechDemo : public engine::app::Application {
 public:
  explicit SpritesTilemapsTechDemo(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::SetAssetRoot(".");
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);
    scene_path_ =
        (std::filesystem::temp_directory_path() / "age_tech_sprites_tilemaps.scene").string();

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("left", {KeyCode::A, KeyCode::Left});
    Input::BindAction("right", {KeyCode::D, KeyCode::Right});
    Input::BindAction("up", {KeyCode::W, KeyCode::Up});
    Input::BindAction("down", {KeyCode::S, KeyCode::Down});
    Input::BindAction("attack", {KeyCode::Space});
    Input::BindAction("flip_y", {KeyCode::F});
    Input::BindAction("toggle_colliders", {KeyCode::C});
    Input::BindAction("save_scene", {KeyCode::F5});
    Input::BindAction("load_scene", {KeyCode::F9});

    engine::physics::ResetPhysicsContacts(registry_);
    BuildWorld();
    BindEntityEvents();

    std::cout << "Tech Demo (Nearest/Flip/Pivot Sprites, Multi-Layer Tilemaps & Scene Round-Trip) "
              << "started." << std::endl;
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;

    if (event_banner_timer_ > 0.0f) {
      event_banner_timer_ -= dt;
    }

    if (Input::IsActionJustPressed("toggle_colliders")) {
      show_colliders_ = !show_colliders_;
    }
    if (Input::IsActionJustPressed("save_scene")) {
      if (engine::ecs::SceneSerializer::Save(scene_path_, registry_)) {
        status_banner_ = "Saved scene to temp (.scene)";
        event_banner_timer_ = 2.0f;
      }
    }
    if (Input::IsActionJustPressed("load_scene")) {
      if (engine::ecs::SceneSerializer::Load(scene_path_, registry_)) {
        engine::physics::ResetPhysicsContacts(registry_);
        engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);
        LocateSceneEntities();
        BindEntityEvents();
        status_banner_ = "Reloaded scene via SceneSerializer::Load";
        event_banner_timer_ = 2.0f;
      }
    }

    if (auto* rb = registry_.TryGetComponent<engine::ecs::RigidBody2DComponent>(hero_)) {
      const float speed = 200.0f;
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

      if (auto* sp = registry_.TryGetComponent<engine::ecs::SpriteComponent>(hero_)) {
        if (rb->velocity.x < -1.0f) {
          sp->flip_x = true;
        } else if (rb->velocity.x > 1.0f) {
          sp->flip_x = false;
        }
        if (Input::IsActionJustPressed("flip_y")) {
          sp->flip_y = !sp->flip_y;
        }
        if (Input::IsActionJustPressed("attack")) {
          engine::ecs::AnimationSystem::PlayClip(registry_, hero_, "attack", true);
        } else if (engine::ecs::AnimationSystem::GetCurrentClip(registry_, hero_) != "attack") {
          const bool moving = (rb->velocity.x != 0.0f || rb->velocity.y != 0.0f);
          engine::ecs::AnimationSystem::PlayClip(registry_, hero_, moving ? "run" : "idle");
        }
      }
    }

    engine::physics::StepPhysics2D(registry_, dt);
    engine::ecs::TransformHierarchySystem::Update(registry_);
    engine::ecs::AnimationSystem::Update(registry_, dt);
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

    // 1. Multi-layer tilemap (ground z=0, hazard triggers z=1, non-collidable canopy z=5)
    engine::ecs::TilemapSystem::Render(registry_);

    // 2. Hero sprite with nearest sampling, flip_x/flip_y, bottom-center pivot, and frame UVs
    if (const auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(hero_)) {
      if (const auto* sp = registry_.TryGetComponent<engine::ecs::SpriteComponent>(hero_)) {
        engine::renderer::draw2d::SpriteDrawParams draw;
        sp->animation.GetFrameUVs(&draw.uv_min, &draw.uv_max);
        draw.pivot = sp->pivot;
        draw.flip_x = sp->flip_x;
        draw.flip_y = sp->flip_y;
        draw.tint = sp->color;
        draw.rotation_radians = tf->rotation_radians;

        if (sp->texture && sp->texture->IsLoaded()) {
          engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(tf->position, sp->size,
                                                                        sp->texture, draw);
        } else {
          engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
              tf->position, sp->size, engine::renderer::draw2d::Color(0.95f, 0.85f, 0.35f, 1.0f));
        }
      }
    }

    // 3. Toggleable collider overlay distinguishing solid walls (Green) vs. trigger zones (Yellow)
    if (show_colliders_) {
      if (const auto* tm =
              registry_.TryGetComponent<engine::ecs::TilemapComponent>(tilemap_entity_)) {
        for (const auto col_ent : tm->baked_collider_entities) {
          const auto* ctf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(col_ent);
          const auto* cbc = registry_.TryGetComponent<engine::ecs::BoxCollider2DComponent>(col_ent);
          if (ctf != nullptr && cbc != nullptr) {
            const auto col = cbc->is_trigger ? engine::renderer::draw2d::Color::Yellow()
                                             : engine::renderer::draw2d::Color::Green();
            engine::renderer::draw2d::PrimitiveRenderer::DrawRectOutline(
                ctf->position.x + 1.0f, ctf->position.y + 1.0f, cbc->size.x - 2.0f,
                cbc->size.y - 2.0f, col, 2.0f);
          }
        }
      }
    }

    if (font_ && font_->GetAtlasTexture()) {
      const auto clip = engine::ecs::AnimationSystem::GetCurrentClip(registry_, hero_);
      std::string top =
          "Tech Demo: Sprites + Multi-Layer Tilemap + SceneSerializer | Clip: " + clip;
      if (event_banner_timer_ > 0.0f && !status_banner_.empty()) {
        top += " | Event: " + status_banner_;
      }
      font_->DrawString(top, {16.0f, height - 28.0f}, engine::renderer::draw2d::Color::White());
      font_->DrawString(
          "WASD: Move | Space: Attack | F: FlipY | C: Colliders | F5/F9: Save/Load Scene",
          {16.0f, 14.0f}, engine::renderer::draw2d::Color::White());
    }

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    engine::physics::ResetPhysicsContacts(registry_);
    registry_ = engine::ecs::Registry();
    font_.reset();
    std::error_code ec;
    std::filesystem::remove(scene_path_, ec);
  }

 private:
  void BuildWorld() {
    engine::renderer::tilemap::TilesetLoadOptions load_opts;
    load_opts.load_texture = false;
    std::string err;
    if (!engine::renderer::tilemap::TilesetLoader::LoadFromFile(
            "demos/tech/sprites_tilemaps/tech_tileset.lua", &tileset_, &err, load_opts)) {
      std::cerr << "Tileset load failed: " << err << std::endl;
    }

    const auto root = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(root, "WorldRoot");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(root,
                                                              engine::math::Vector2(0.0f, 0.0f));

    tilemap_entity_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(tilemap_entity_, "LevelMap");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(tilemap_entity_,
                                                              engine::math::Vector2(0.0f, 0.0f));
    engine::ecs::Hierarchy::SetParent(registry_, tilemap_entity_, root);

    auto& tm = registry_.AddComponent<engine::ecs::TilemapComponent>(tilemap_entity_);
    tm.map.Resize(20, 11, -1);
    tm.map.ApplyTileset(tileset_);

    const std::size_t ground = tm.map.AddLayer("ground", 0.0f, true, kTileFloor);
    const std::size_t triggers = tm.map.AddLayer("triggers", 1.0f, true, -1);
    const std::size_t canopy = tm.map.AddLayer("canopy", 5.0f, false, -1);

    for (int x = 0; x < tm.map.width; ++x) {
      tm.map.SetLayerTile(ground, x, 0, kTileWallBase);
      tm.map.SetLayerTile(ground, x, tm.map.height - 1, kTileWallBase);
    }
    for (int y = 0; y < tm.map.height; ++y) {
      tm.map.SetLayerTile(ground, 0, y, kTileWallBase);
      tm.map.SetLayerTile(ground, tm.map.width - 1, y, kTileWallBase);
    }
    tm.map.SetLayerTile(ground, 6, 4, kTileWallBase);
    tm.map.SetLayerTile(ground, 7, 4, kTileWallBase);
    tm.map.SetLayerTile(ground, 12, 6, kTileWallBase);

    tm.map.SetLayerTile(triggers, 9, 4, kTileHazardTrigger);
    tm.map.SetLayerTile(triggers, 10, 4, kTileHazardTrigger);

    // Overhead non-collidable canopy spanning over the center path
    for (int x = 8; x <= 11; ++x) {
      tm.map.SetLayerTile(canopy, x, 7, kTileCanopy);
    }

    engine::renderer::tilemap::ApplyAutotiling(&tm.map, tileset_);

    hero_ = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(hero_, "Hero");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        hero_, engine::math::Vector2(144.0f, 144.0f));
    registry_.AddComponent<engine::ecs::RigidBody2DComponent>(hero_);
    auto& bc = registry_.AddComponent<engine::ecs::BoxCollider2DComponent>(
        hero_, engine::math::Vector2(30.0f, 30.0f));
    bc.offset = {7.0f, 0.0f};
    bc.layer = 0x1u;
    bc.mask = 0xFFFFFFFFu;

    engine::renderer::hal::TextureSpecification pixel_spec;
    pixel_spec.filter = engine::renderer::hal::TextureFilter::kNearest;
    pixel_spec.wrap = engine::renderer::hal::TextureWrap::kClampToEdge;
    pixel_spec.generate_mips = false;

    auto& sp = registry_.AddComponent<engine::ecs::SpriteComponent>(hero_);
    sp.size = {44.0f, 44.0f};
    sp.pivot = {0.5f, 0.0f};
    sp.texture = engine::assets::AssetManager::GetTexture("demos/assets/hero_run.png", pixel_spec);

    // Tight 294x294 square sub-regions inside the 1376x768 hero_run.png atlas
    // (OpenGL bottom-left UV space, accounting for stbi_set_flip_vertically_on_load(1)).
    const engine::renderer::sprites::SpriteFrame kFrame0{{71.0f / 1376.0f, 237.0f / 768.0f},
                                                         {365.0f / 1376.0f, 531.0f / 768.0f},
                                                         0.12f,
                                                         "step_left"};
    const engine::renderer::sprites::SpriteFrame kFrame1{
        {375.0f / 1376.0f, 237.0f / 768.0f}, {669.0f / 1376.0f, 531.0f / 768.0f}, 0.12f, ""};
    const engine::renderer::sprites::SpriteFrame kFrame2{{736.0f / 1376.0f, 237.0f / 768.0f},
                                                         {1030.0f / 1376.0f, 531.0f / 768.0f},
                                                         0.12f,
                                                         "step_right"};
    const engine::renderer::sprites::SpriteFrame kFrame3{
        {1040.0f / 1376.0f, 237.0f / 768.0f}, {1334.0f / 1376.0f, 531.0f / 768.0f}, 0.12f, ""};

    engine::renderer::sprites::SpriteAnimation idle;
    idle.fps = 4.0f;
    idle.loop = true;
    idle.frames = {kFrame1};

    engine::renderer::sprites::SpriteAnimation run;
    run.fps = 8.0f;
    run.loop = true;
    run.frames = {kFrame0, kFrame1, kFrame2, kFrame3};

    engine::renderer::sprites::SpriteAnimation attack;
    attack.fps = 12.0f;
    attack.loop = false;
    attack.next_clip = "idle";
    engine::renderer::sprites::SpriteFrame windup = kFrame1;
    windup.duration = 0.07f;
    windup.event_name = "windup";
    engine::renderer::sprites::SpriteFrame slash = kFrame0;
    slash.duration = 0.12f;
    slash.event_name = "slash_hit";
    attack.frames = {windup, slash};

    sp.clips["idle"] = idle;
    sp.clips["run"] = run;
    sp.clips["attack"] = attack;
    engine::ecs::AnimationSystem::PlayClip(registry_, hero_, "idle");

    engine::ecs::TransformHierarchySystem::Update(registry_);
    engine::ecs::TilemapSystem::SyncAllDirtyColliders(registry_);
  }

  void LocateSceneEntities() {
    hero_ = engine::ecs::kNullEntity;
    tilemap_entity_ = engine::ecs::kNullEntity;
    registry_.GetView<engine::ecs::TagComponent>().Each(
        [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
          if (tag.tag == "Hero") {
            hero_ = eid;
          } else if (tag.tag == "LevelMap") {
            tilemap_entity_ = eid;
          }
        });
  }

  void BindEntityEvents() {
    if (hero_ == engine::ecs::kNullEntity) {
      return;
    }
    registry_.Events().Subscribe(hero_, "anim_frame", [&](engine::ecs::EntityEvent& ev) {
      status_banner_ = "anim_frame(" + ev.payload + ")";
      event_banner_timer_ = 1.0f;
    });
    registry_.Events().Subscribe(hero_, "anim_finished", [&](engine::ecs::EntityEvent& ev) {
      status_banner_ = "anim_finished(" + ev.payload + ")";
      event_banner_timer_ = 1.0f;
    });
    registry_.Events().Subscribe(hero_, "trigger_enter", [&](engine::ecs::EntityEvent& /*ev*/) {
      status_banner_ = "trigger_enter(hazard_rune)";
      event_banner_timer_ = 1.5f;
    });
  }

  engine::ecs::Registry registry_;
  engine::ecs::EntityId hero_ = engine::ecs::kNullEntity;
  engine::ecs::EntityId tilemap_entity_ = engine::ecs::kNullEntity;
  engine::renderer::tilemap::Tileset tileset_;
  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  std::string scene_path_;
  std::string status_banner_;
  float event_banner_timer_ = 0.0f;
  bool show_colliders_ = true;
};

}  // namespace

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Tech Demo - Sprite Sheets, Multi-Layer Tilemaps & Serialization";
  config.width = 960;
  config.height = 540;
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  SpritesTilemapsTechDemo app(std::move(config));
  return app.Run();
}
