#include "engine/engine.h"
#include "engine/renderer/draw2d/font.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct DemoScene {
  engine::ecs::EntityId tank = engine::ecs::kNullEntity;
  engine::ecs::EntityId turret = engine::ecs::kNullEntity;
  engine::ecs::EntityId barrel = engine::ecs::kNullEntity;
  engine::ecs::EntityId shield = engine::ecs::kNullEntity;
  engine::ecs::EntityId shield_glow = engine::ecs::kNullEntity;
  std::vector<engine::ecs::EntityId> moons;

  float tank_hp = 100.0f;
  bool shield_active = true;
  float orbit_time = 0.0f;
  std::unordered_map<engine::ecs::EntityId, float> flash_timers;
};

}  // namespace

class HierarchyDemoApp : public engine::app::Application {
 public:
  explicit HierarchyDemoApp(engine::app::AppConfig config)
      : engine::app::Application(std::move(config)) {}

 protected:
  void OnInit() override {
    engine::assets::AssetManager::Clear();
    font_ = engine::assets::AssetManager::GetFont(
        engine::assets::AssetManager::ResolvePath("thirdparty/fonts/Quicksand-Regular.ttf"), 17);

    using engine::input::Input;
    using engine::input::KeyCode;
    Input::ClearActions();
    Input::BindAction("move_left", {KeyCode::Left, KeyCode::A});
    Input::BindAction("move_right", {KeyCode::Right, KeyCode::D});
    Input::BindAction("move_up", {KeyCode::Up, KeyCode::W});
    Input::BindAction("move_down", {KeyCode::Down, KeyCode::S});
    Input::BindAction("rot_ccw", {KeyCode::Q});
    Input::BindAction("rot_cw", {KeyCode::E});
    Input::BindAction("fire_hit", {KeyCode::Space});
    Input::BindAction("broadcast_flash", {KeyCode::F});
    Input::BindAction("toggle_shield", {KeyCode::Tab, KeyCode::G});
    Input::BindAction("destroy_turret", {KeyCode::X});
    Input::BindAction("reset_scene", {KeyCode::R});

    lua_.RegisterEngineBindings();

    auto& global_bus = engine::core::EventBus::Global();
    global_bus.Clear();
    global_bus.Subscribe("route_step",
                         [&](const std::string& step) { current_route_steps_.push_back(step); });

    BuildScene();
  }

  void OnUpdate(float dt) override {
    using engine::input::Input;

    scene_.orbit_time += dt;
    for (auto& [eid, timer] : scene_.flash_timers) {
      if (timer > 0.0f) {
        timer = std::max(0.0f, timer - dt);
      }
    }

    // Rotate Turret locally with Q / E
    if (registry_.IsAlive(scene_.turret)) {
      if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(scene_.turret)) {
        if (Input::IsActionPressed("rot_ccw")) {
          tf->rotation_radians += 2.4f * dt;
        }
        if (Input::IsActionPressed("rot_cw")) {
          tf->rotation_radians -= 2.4f * dt;
        }
      }
    }

    // Update local Moon orbits (world positions follow Tank automatically!)
    for (std::size_t i = 0; i < scene_.moons.size(); ++i) {
      const auto moon = scene_.moons[i];
      if (!registry_.IsAlive(moon)) {
        continue;
      }
      if (auto* tf = registry_.TryGetComponent<engine::ecs::Transform2DComponent>(moon)) {
        const float angle = scene_.orbit_time * 1.4f + static_cast<float>(i) * 2.094395f;
        tf->position.x = std::cos(angle) * 125.0f;
        tf->position.y = std::sin(angle) * 125.0f;
      }
    }

    // Run Lua entity scripts (initializes tank.lua & turret.lua on_self hooks)
    engine::scripting::ScriptSystem::Update(registry_, lua_, dt);

    // Interactive event & hierarchy actions
    if (Input::IsActionJustPressed("fire_hit")) {
      if (registry_.IsAlive(scene_.barrel)) {
        current_route_steps_.clear();
        const bool consumed = registry_.Events().EmitUp(scene_.barrel, "hit", "15");
        std::string line = "EmitUp('hit'): ";
        for (std::size_t i = 0; i < current_route_steps_.size(); ++i) {
          if (i > 0) {
            line += " -> ";
          }
          line += current_route_steps_[i];
        }
        if (!consumed) {
          line += " (unconsumed)";
        }
        PushLog(line);
      } else {
        PushLog("EmitUp('hit'): Barrel already destroyed!");
      }
    }

    if (Input::IsActionJustPressed("broadcast_flash")) {
      if (registry_.IsAlive(scene_.tank)) {
        current_route_steps_.clear();
        registry_.Events().EmitDown(scene_.tank, "flash", "1");
        std::string line = "EmitDown('flash'): ";
        for (std::size_t i = 0; i < current_route_steps_.size(); ++i) {
          if (i > 0) {
            line += ", ";
          }
          line += current_route_steps_[i];
        }
        PushLog(line);
      }
    }

    if (Input::IsActionJustPressed("toggle_shield")) {
      scene_.shield_active = !scene_.shield_active;
      PushLog(std::string("Shield branch pruning: ") +
              (scene_.shield_active ? "ACTIVE (blocks ShieldGlow)" : "OFF (ShieldGlow flashes)"));
    }

    if (Input::IsActionJustPressed("destroy_turret")) {
      if (registry_.IsAlive(scene_.turret)) {
        registry_.DestroyEntity(scene_.turret);
        PushLog("DestroyEntity(Turret) -> cascaded to Barrel & cleaned listeners");
      }
    }

    if (Input::IsActionJustPressed("reset_scene")) {
      BuildScene();
    }

    registry_.FlushDestroyed();

    // Propagate local Transform2DComponent -> WorldTransform2DComponent
    engine::ecs::TransformHierarchySystem::Update(registry_);
  }

  void OnRender(float width, float height) override {
    engine::renderer::draw2d::PrimitiveRenderer::ResetStats();
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(width, height);

    auto pick_color = [&](engine::ecs::EntityId id, const engine::renderer::draw2d::Color& base) {
      auto it = scene_.flash_timers.find(id);
      if (it != scene_.flash_timers.end() && it->second > 0.0f) {
        return engine::renderer::draw2d::Color::White();
      }
      return base;
    };

    // Draw parent-child tether lines first so the tree structure is crystal clear
    registry_.GetView<engine::ecs::WorldTransform2DComponent>().Each(
        [&](engine::ecs::EntityId eid, const engine::ecs::WorldTransform2DComponent& child_wt) {
          const auto parent = engine::ecs::Hierarchy::GetParent(registry_, eid);
          if (parent != engine::ecs::kNullEntity) {
            if (const auto* parent_wt =
                    registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(parent)) {
              engine::renderer::draw2d::PrimitiveRenderer::DrawLine(
                  parent_wt->position, child_wt.position,
                  engine::renderer::draw2d::Color(0.35f, 0.45f, 0.60f, 0.8f), 2.0f);
            }
          }
        });

    // Tank body + HP bar
    if (const auto* wt =
            registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(scene_.tank)) {
      engine::renderer::draw2d::PrimitiveRenderer::DrawRotatedQuad(
          wt->position.x - 36.0f, wt->position.y - 28.0f, 72.0f, 56.0f, wt->rotation_radians,
          pick_color(scene_.tank, engine::renderer::draw2d::Color(0.20f, 0.68f, 0.42f, 1.0f)));

      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          wt->position.x - 36.0f, wt->position.y + 40.0f, 72.0f, 8.0f,
          engine::renderer::draw2d::Color(0.25f, 0.12f, 0.12f, 1.0f));
      engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
          wt->position.x - 36.0f, wt->position.y + 40.0f, 72.0f * (scene_.tank_hp / 100.0f), 8.0f,
          engine::renderer::draw2d::Color(0.25f, 0.95f, 0.45f, 1.0f));
    }

    // Turret + Barrel
    if (registry_.IsAlive(scene_.turret)) {
      if (const auto* wt =
              registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(scene_.turret)) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
            wt->position, 20.0f,
            pick_color(scene_.turret, engine::renderer::draw2d::Color(0.22f, 0.78f, 0.95f, 1.0f)));
      }
    }
    if (registry_.IsAlive(scene_.barrel)) {
      if (const auto* wt =
              registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(scene_.barrel)) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawRotatedQuad(
            wt->position.x - 18.0f, wt->position.y - 6.0f, 36.0f, 12.0f, wt->rotation_radians,
            pick_color(scene_.barrel, engine::renderer::draw2d::Color(0.95f, 0.65f, 0.20f, 1.0f)));
      }
    }

    // Shield + ShieldGlow
    if (registry_.IsAlive(scene_.shield)) {
      if (const auto* wt =
              registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(scene_.shield)) {
        const auto shield_col = scene_.shield_active
                                    ? engine::renderer::draw2d::Color(0.25f, 0.85f, 1.0f, 0.95f)
                                    : engine::renderer::draw2d::Color(0.42f, 0.45f, 0.52f, 0.65f);
        engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
            wt->position, 18.0f, pick_color(scene_.shield, shield_col));
      }
    }
    if (registry_.IsAlive(scene_.shield_glow)) {
      if (const auto* wt = registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
              scene_.shield_glow)) {
        engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
            wt->position, 10.0f,
            pick_color(scene_.shield_glow,
                       engine::renderer::draw2d::Color(0.75f, 0.45f, 1.0f, 1.0f)));
      }
    }

    // Moons
    for (engine::ecs::EntityId moon : scene_.moons) {
      if (registry_.IsAlive(moon)) {
        if (const auto* wt =
                registry_.TryGetComponent<engine::ecs::WorldTransform2DComponent>(moon)) {
          engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
              wt->position, 9.0f,
              pick_color(moon, engine::renderer::draw2d::Color(0.95f, 0.85f, 0.30f, 1.0f)));
        }
      }
    }

    // HUD & Event Route Log
    if (font_) {
      const auto white = engine::renderer::draw2d::Color::White();
      const auto cyan = engine::renderer::draw2d::Color(0.35f, 0.92f, 1.0f, 1.0f);
      const auto amber = engine::renderer::draw2d::Color(1.0f, 0.80f, 0.32f, 1.0f);

      font_->DrawString("ECS-04: Object Trees & Hierarchical EntityEvents Demo", {20.0f, 608.0f},
                        cyan);
      font_->DrawString(
          "[WASD/Arrows] Move Tank Root  |  [Q/E] Rotate Turret  |  [SPACE] "
          "EmitUp('hit') from Barrel",
          {20.0f, 582.0f}, white);
      font_->DrawString(
          "[F] EmitDown('flash') from Tank  |  [G/Tab] Toggle Shield Prune  |  "
          "[X] Cascade-Destroy Turret  |  [R] Reset",
          {20.0f, 558.0f}, white);

      const std::string stats =
          "Alive Entities: " + std::to_string(registry_.AliveCount()) +
          " | Entity Listeners: " + std::to_string(registry_.Events().TotalListenerCount()) +
          " | Tank HP: " + std::to_string(static_cast<int>(scene_.tank_hp)) +
          " | Shield Prune: " + (scene_.shield_active ? "ON" : "OFF");
      font_->DrawString(stats, {20.0f, 530.0f}, amber);

      float y = 148.0f;
      font_->DrawString("Event Route Log:", {20.0f, y}, cyan);
      y -= 22.0f;
      for (auto it = route_log_.rbegin(); it != route_log_.rend(); ++it) {
        font_->DrawString(*it, {20.0f, y}, white);
        y -= 20.0f;
      }
    }

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    lua_.ClearEventListeners();
    engine::core::EventBus::Global().Clear();
    font_.reset();
    std::cout << "Hierarchy demo completed (alive=" << registry_.AliveCount() << ")." << std::endl;
  }

 private:
  void PushLog(const std::string& line) {
    route_log_.push_back(line);
    while (route_log_.size() > 6) {
      route_log_.pop_front();
    }
  }

  void BuildScene() {
    lua_.ClearEventListeners();
    registry_ = engine::ecs::Registry();
    lua_.BindRegistry(&registry_);

    scene_ = DemoScene{};
    scene_.tank_hp = 100.0f;
    scene_.shield_active = true;

    scene_.tank = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(scene_.tank, "Tank");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        scene_.tank, engine::math::Vector2(480.0f, 310.0f));
    registry_.AddComponent<engine::ecs::ScriptComponent>(
        scene_.tank, engine::assets::AssetManager::ResolvePath(
                         "demos/tutorials/03_lua_hierarchy_events/tank.lua"));

    scene_.turret = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(scene_.turret, "Turret");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(
        scene_.turret, engine::math::Vector2(0.0f, 0.0f), engine::math::Vector2(1.0f, 1.0f), 0.4f);
    registry_.AddComponent<engine::ecs::ScriptComponent>(
        scene_.turret, engine::assets::AssetManager::ResolvePath(
                           "demos/tutorials/03_lua_hierarchy_events/turret.lua"));
    engine::ecs::Hierarchy::SetParent(registry_, scene_.turret, scene_.tank);

    scene_.barrel = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(scene_.barrel, "Barrel");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(scene_.barrel,
                                                              engine::math::Vector2(44.0f, 0.0f));
    engine::ecs::Hierarchy::SetParent(registry_, scene_.barrel, scene_.turret);

    scene_.shield = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(scene_.shield, "Shield");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(scene_.shield,
                                                              engine::math::Vector2(-78.0f, 56.0f));
    engine::ecs::Hierarchy::SetParent(registry_, scene_.shield, scene_.tank);

    scene_.shield_glow = registry_.CreateEntity();
    registry_.AddComponent<engine::ecs::TagComponent>(scene_.shield_glow, "ShieldGlow");
    registry_.AddComponent<engine::ecs::Transform2DComponent>(scene_.shield_glow,
                                                              engine::math::Vector2(0.0f, 38.0f));
    engine::ecs::Hierarchy::SetParent(registry_, scene_.shield_glow, scene_.shield);

    for (int i = 0; i < 3; ++i) {
      const auto moon = registry_.CreateEntity();
      registry_.AddComponent<engine::ecs::TagComponent>(moon, "Moon" + std::to_string(i + 1));
      registry_.AddComponent<engine::ecs::Transform2DComponent>(
          moon, engine::math::Vector2(115.0f, 0.0f));
      engine::ecs::Hierarchy::SetParent(registry_, moon, scene_.tank);
      scene_.moons.push_back(moon);
    }

    registry_.Events().Subscribe(scene_.barrel, "hit", [&](engine::ecs::EntityEvent&) {
      current_route_steps_.push_back("Barrel(origin)");
    });

    registry_.Events().Subscribe(scene_.tank, "hit", [&](engine::ecs::EntityEvent& ev) {
      const float dmg = std::atof(ev.payload.c_str());
      scene_.tank_hp = std::max(0.0f, scene_.tank_hp - dmg);
      scene_.flash_timers[scene_.tank] = 0.25f;
    });

    auto bind_flash = [&](engine::ecs::EntityId id, const std::string& label, bool is_shield) {
      registry_.Events().Subscribe(id, "flash",
                                   [&, id, label, is_shield](engine::ecs::EntityEvent& ev) {
                                     if (is_shield && scene_.shield_active) {
                                       current_route_steps_.push_back(label + "[PRUNED]");
                                       ev.consumed = true;
                                       return;
                                     }
                                     scene_.flash_timers[id] = 0.40f;
                                     current_route_steps_.push_back(label);
                                   });
    };

    bind_flash(scene_.tank, "Tank", false);
    bind_flash(scene_.turret, "Turret", false);
    bind_flash(scene_.barrel, "Barrel", false);
    bind_flash(scene_.shield, "Shield", true);
    bind_flash(scene_.shield_glow, "ShieldGlow", false);
    for (std::size_t i = 0; i < scene_.moons.size(); ++i) {
      bind_flash(scene_.moons[i], "Moon" + std::to_string(i + 1), false);
    }

    PushLog("Scene built: Tank -> {Turret->Barrel, Shield->Glow, Moon x3}");
  }

  std::shared_ptr<engine::renderer::draw2d::Font> font_;
  std::deque<std::string> route_log_;
  engine::ecs::Registry registry_;
  engine::scripting::LuaState lua_;
  DemoScene scene_;
  std::vector<std::string> current_route_steps_;
};

int main(int argc, char** argv) {
  engine::app::AppConfig config;
  config.title = "Agentic Game Engine - ECS Object Trees & Hierarchical Events";
  config.width = 1024;
  config.height = 640;
  config.clear_color = engine::renderer::draw2d::Color(0.07f, 0.09f, 0.13f, 1.0f);
  config.max_frames = engine::app::Application::ParseMaxFrames(argc, argv);

  HierarchyDemoApp app(std::move(config));
  return app.Run();
}
