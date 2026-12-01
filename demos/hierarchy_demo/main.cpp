#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

std::string ResolveAssetPath(const std::string& relative) {
  if (std::filesystem::exists(relative)) {
    return relative;
  }
  const std::string parent = "../../" + relative;
  if (std::filesystem::exists(parent)) {
    return parent;
  }
  return relative;
}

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

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - ECS Object Trees & Hierarchical Events";
  props.width = 1024;
  props.height = 640;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    std::cerr << "Failed to create window." << std::endl;
    return 1;
  }

  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  engine::core::AssetManager::Clear();
  auto font = engine::core::AssetManager::GetFont(
      ResolveAssetPath("thirdparty/fonts/Quicksand-Regular.ttf"), 17);

  // Input action bindings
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

  std::deque<std::string> route_log;
  auto push_log = [&](const std::string& line) {
    route_log.push_back(line);
    while (route_log.size() > 6) {
      route_log.pop_front();
    }
  };

  engine::ecs::Registry registry;
  engine::scripting::LuaState lua;
  lua.RegisterEngineBindings();

  DemoScene scene;
  std::vector<std::string> current_route_steps;

  auto& global_bus = engine::core::EventBus::Global();
  global_bus.Clear();
  global_bus.Subscribe("route_step", [&](const std::string& step) {
    current_route_steps.push_back(step);
  });

  auto build_scene = [&]() {
    lua.ClearEventListeners();
    registry = engine::ecs::Registry();
    lua.BindRegistry(&registry);

    scene = DemoScene{};
    scene.tank_hp = 100.0f;
    scene.shield_active = true;

    // 1. Root Tank
    scene.tank = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(scene.tank, "Tank");
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        scene.tank, engine::math::Vector2(480.0f, 310.0f));
    registry.AddComponent<engine::ecs::ScriptComponent>(
        scene.tank, ResolveAssetPath("demos/hierarchy_demo/tank.lua"));

    // 2. Child Turret -> Grandchild Barrel
    scene.turret = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(scene.turret, "Turret");
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        scene.turret, engine::math::Vector2(0.0f, 0.0f),
        engine::math::Vector2(1.0f, 1.0f), 0.4f);
    registry.AddComponent<engine::ecs::ScriptComponent>(
        scene.turret, ResolveAssetPath("demos/hierarchy_demo/turret.lua"));
    engine::ecs::Hierarchy::SetParent(registry, scene.turret, scene.tank);

    scene.barrel = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(scene.barrel, "Barrel");
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        scene.barrel, engine::math::Vector2(44.0f, 0.0f));
    engine::ecs::Hierarchy::SetParent(registry, scene.barrel, scene.turret);

    // 3. Child Shield -> Grandchild ShieldGlow
    scene.shield = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(scene.shield, "Shield");
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        scene.shield, engine::math::Vector2(-78.0f, 56.0f));
    engine::ecs::Hierarchy::SetParent(registry, scene.shield, scene.tank);

    scene.shield_glow = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(scene.shield_glow,
                                                     "ShieldGlow");
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        scene.shield_glow, engine::math::Vector2(0.0f, 38.0f));
    engine::ecs::Hierarchy::SetParent(registry, scene.shield_glow, scene.shield);

    // 4. Three Orbiting Moons attached to Tank
    for (int i = 0; i < 3; ++i) {
      const auto moon = registry.CreateEntity();
      registry.AddComponent<engine::ecs::TagComponent>(
          moon, "Moon" + std::to_string(i + 1));
      registry.AddComponent<engine::ecs::Transform2DComponent>(
          moon, engine::math::Vector2(115.0f, 0.0f));
      engine::ecs::Hierarchy::SetParent(registry, moon, scene.tank);
      scene.moons.push_back(moon);
    }

    // Subscribe C++ EntityEvents handlers for bubble & broadcast tracing
    registry.Events().Subscribe(
        scene.barrel, "hit", [&](engine::ecs::EntityEvent&) {
          current_route_steps.push_back("Barrel(origin)");
        });

    registry.Events().Subscribe(
        scene.tank, "hit", [&](engine::ecs::EntityEvent& ev) {
          const float dmg = std::atof(ev.payload.c_str());
          scene.tank_hp = std::max(0.0f, scene.tank_hp - dmg);
          scene.flash_timers[scene.tank] = 0.25f;
          // Note: tank.lua's on_self("hit") marks consumed = true; if tank.lua
          // hasn't run yet on frame 0, ensure Tank consumes.
        });

    auto bind_flash = [&](engine::ecs::EntityId id, const std::string& label,
                          bool is_shield) {
      registry.Events().Subscribe(
          id, "flash", [&, id, label, is_shield](engine::ecs::EntityEvent& ev) {
            if (is_shield && scene.shield_active) {
              current_route_steps.push_back(label + "[PRUNED]");
              ev.consumed = true;
              return;
            }
            scene.flash_timers[id] = 0.40f;
            current_route_steps.push_back(label);
          });
    };

    bind_flash(scene.tank, "Tank", false);
    bind_flash(scene.turret, "Turret", false);
    bind_flash(scene.barrel, "Barrel", false);
    bind_flash(scene.shield, "Shield", true);
    bind_flash(scene.shield_glow, "ShieldGlow", false);
    for (std::size_t i = 0; i < scene.moons.size(); ++i) {
      bind_flash(scene.moons[i], "Moon" + std::to_string(i + 1), false);
    }

    push_log("Scene built: Tank -> {Turret->Barrel, Shield->Glow, Moon x3}");
  };

  build_scene();

  engine::core::Clock clock;
  int frame = 0;

  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    scene.orbit_time += dt;
    for (auto& [eid, timer] : scene.flash_timers) {
      if (timer > 0.0f) {
        timer = std::max(0.0f, timer - dt);
      }
    }

    Input::Update();

    // Rotate Turret locally with Q / E
    if (registry.IsAlive(scene.turret)) {
      if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(
              scene.turret)) {
        if (Input::IsActionPressed("rot_ccw")) {
          tf->rotation_radians += 2.4f * dt;
        }
        if (Input::IsActionPressed("rot_cw")) {
          tf->rotation_radians -= 2.4f * dt;
        }
      }
    }

    // Update local Moon orbits (world positions follow Tank automatically!)
    for (std::size_t i = 0; i < scene.moons.size(); ++i) {
      const auto moon = scene.moons[i];
      if (!registry.IsAlive(moon)) {
        continue;
      }
      if (auto* tf =
              registry.TryGetComponent<engine::ecs::Transform2DComponent>(
                  moon)) {
        const float angle =
            scene.orbit_time * 1.4f + static_cast<float>(i) * 2.094395f;
        tf->position.x = std::cos(angle) * 125.0f;
        tf->position.y = std::sin(angle) * 125.0f;
      }
    }

    // Run Lua entity scripts (initializes tank.lua & turret.lua on_self hooks)
    engine::scripting::ScriptSystem::Update(registry, lua, dt);

    // Interactive event & hierarchy actions
    if (Input::IsActionJustPressed("fire_hit")) {
      if (registry.IsAlive(scene.barrel)) {
        current_route_steps.clear();
        const bool consumed =
            registry.Events().EmitUp(scene.barrel, "hit", "15");
        std::string line = "EmitUp('hit'): ";
        for (std::size_t i = 0; i < current_route_steps.size(); ++i) {
          if (i > 0) {
            line += " -> ";
          }
          line += current_route_steps[i];
        }
        if (!consumed) {
          line += " (unconsumed)";
        }
        push_log(line);
      } else {
        push_log("EmitUp('hit'): Barrel already destroyed!");
      }
    }

    if (Input::IsActionJustPressed("broadcast_flash")) {
      if (registry.IsAlive(scene.tank)) {
        current_route_steps.clear();
        registry.Events().EmitDown(scene.tank, "flash", "1");
        std::string line = "EmitDown('flash'): ";
        for (std::size_t i = 0; i < current_route_steps.size(); ++i) {
          if (i > 0) {
            line += ", ";
          }
          line += current_route_steps[i];
        }
        push_log(line);
      }
    }

    if (Input::IsActionJustPressed("toggle_shield")) {
      scene.shield_active = !scene.shield_active;
      push_log(std::string("Shield branch pruning: ") +
               (scene.shield_active ? "ACTIVE (blocks ShieldGlow)"
                                    : "OFF (ShieldGlow flashes)"));
    }

    if (Input::IsActionJustPressed("destroy_turret")) {
      if (registry.IsAlive(scene.turret)) {
        registry.DestroyEntity(scene.turret);
        push_log("DestroyEntity(Turret) -> cascaded to Barrel & cleaned listeners");
      }
    }

    if (Input::IsActionJustPressed("reset_scene")) {
      build_scene();
    }

    registry.FlushDestroyed();

    // Propagate local Transform2DComponent -> WorldTransform2DComponent
    engine::ecs::TransformHierarchySystem::Update(registry);

    // Render scene
    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());
    engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                                 window->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.07f, 0.09f, 0.13f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(w, h);

    auto pick_color = [&](engine::ecs::EntityId id,
                          const engine::renderer::Color& base) {
      auto it = scene.flash_timers.find(id);
      if (it != scene.flash_timers.end() && it->second > 0.0f) {
        return engine::renderer::Color::White();
      }
      return base;
    };

    // Draw parent-child tether lines first so the tree structure is crystal clear
    registry.GetView<engine::ecs::WorldTransform2DComponent>().Each(
        [&](engine::ecs::EntityId eid,
            const engine::ecs::WorldTransform2DComponent& child_wt) {
          const auto parent = engine::ecs::Hierarchy::GetParent(registry, eid);
          if (parent != engine::ecs::kNullEntity) {
            if (const auto* parent_wt =
                    registry.TryGetComponent<
                        engine::ecs::WorldTransform2DComponent>(parent)) {
              engine::renderer::PrimitiveRenderer::DrawLine(
                  parent_wt->position, child_wt.position,
                  engine::renderer::Color(0.35f, 0.45f, 0.60f, 0.8f), 2.0f);
            }
          }
        });

    // Tank body + HP bar
    if (const auto* wt =
            registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
                scene.tank)) {
      engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
          wt->position.x - 36.0f, wt->position.y - 28.0f, 72.0f, 56.0f,
          wt->rotation_radians,
          pick_color(scene.tank,
                     engine::renderer::Color(0.20f, 0.68f, 0.42f, 1.0f)));

      // HP bar above Tank
      engine::renderer::PrimitiveRenderer::DrawQuad(
          wt->position.x - 36.0f, wt->position.y + 40.0f, 72.0f, 8.0f,
          engine::renderer::Color(0.25f, 0.12f, 0.12f, 1.0f));
      engine::renderer::PrimitiveRenderer::DrawQuad(
          wt->position.x - 36.0f, wt->position.y + 40.0f,
          72.0f * (scene.tank_hp / 100.0f), 8.0f,
          engine::renderer::Color(0.25f, 0.95f, 0.45f, 1.0f));
    }

    // Turret + Barrel
    if (registry.IsAlive(scene.turret)) {
      if (const auto* wt =
              registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
                  scene.turret)) {
        engine::renderer::PrimitiveRenderer::DrawCircle(
            wt->position, 20.0f,
            pick_color(scene.turret,
                       engine::renderer::Color(0.22f, 0.78f, 0.95f, 1.0f)));
      }
    }
    if (registry.IsAlive(scene.barrel)) {
      if (const auto* wt =
              registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
                  scene.barrel)) {
        engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
            wt->position.x - 18.0f, wt->position.y - 6.0f, 36.0f, 12.0f,
            wt->rotation_radians,
            pick_color(scene.barrel,
                       engine::renderer::Color(0.95f, 0.65f, 0.20f, 1.0f)));
      }
    }

    // Shield + ShieldGlow
    if (registry.IsAlive(scene.shield)) {
      if (const auto* wt =
              registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
                  scene.shield)) {
        const auto shield_col =
            scene.shield_active
                ? engine::renderer::Color(0.25f, 0.85f, 1.0f, 0.95f)
                : engine::renderer::Color(0.42f, 0.45f, 0.52f, 0.65f);
        engine::renderer::PrimitiveRenderer::DrawCircle(
            wt->position, 18.0f, pick_color(scene.shield, shield_col));
      }
    }
    if (registry.IsAlive(scene.shield_glow)) {
      if (const auto* wt =
              registry.TryGetComponent<engine::ecs::WorldTransform2DComponent>(
                  scene.shield_glow)) {
        engine::renderer::PrimitiveRenderer::DrawCircle(
            wt->position, 10.0f,
            pick_color(scene.shield_glow,
                       engine::renderer::Color(0.75f, 0.45f, 1.0f, 1.0f)));
      }
    }

    // Moons
    for (engine::ecs::EntityId moon : scene.moons) {
      if (registry.IsAlive(moon)) {
        if (const auto* wt =
                registry.TryGetComponent<
                    engine::ecs::WorldTransform2DComponent>(moon)) {
          engine::renderer::PrimitiveRenderer::DrawCircle(
              wt->position, 9.0f,
              pick_color(moon,
                         engine::renderer::Color(0.95f, 0.85f, 0.30f, 1.0f)));
        }
      }
    }

    // HUD & Event Route Log
    if (font) {
      const auto white = engine::renderer::Color::White();
      const auto cyan = engine::renderer::Color(0.35f, 0.92f, 1.0f, 1.0f);
      const auto amber = engine::renderer::Color(1.0f, 0.80f, 0.32f, 1.0f);

      font->DrawString("ECS-04: Object Trees & Hierarchical EntityEvents Demo",
                       {20.0f, 608.0f}, cyan);
      font->DrawString(
          "[WASD/Arrows] Move Tank Root  |  [Q/E] Rotate Turret  |  [SPACE] "
          "EmitUp('hit') from Barrel",
          {20.0f, 582.0f}, white);
      font->DrawString(
          "[F] EmitDown('flash') from Tank  |  [G/Tab] Toggle Shield Prune  |  "
          "[X] Cascade-Destroy Turret  |  [R] Reset",
          {20.0f, 558.0f}, white);

      const std::string stats =
          "Alive Entities: " + std::to_string(registry.AliveCount()) +
          " | Entity Listeners: " +
          std::to_string(registry.Events().TotalListenerCount()) +
          " | Tank HP: " + std::to_string(static_cast<int>(scene.tank_hp)) +
          " | Shield Prune: " + (scene.shield_active ? "ON" : "OFF");
      font->DrawString(stats, {20.0f, 530.0f}, amber);

      float y = 148.0f;
      font->DrawString("Event Route Log:", {20.0f, y}, cyan);
      y -= 22.0f;
      for (auto it = route_log.rbegin(); it != route_log.rend(); ++it) {
        font->DrawString(*it, {20.0f, y}, white);
        y -= 20.0f;
      }
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  lua.ClearEventListeners();
  global_bus.Clear();
  engine::core::AssetManager::Clear();
  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Hierarchy demo completed (" << frame
            << " frames, alive=" << registry.AliveCount() << ")." << std::endl;
  return 0;
}
