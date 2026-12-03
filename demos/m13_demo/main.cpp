#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "engine/renderer/font.h"

namespace {

constexpr std::uint32_t kLayerSolid = 0x01u;
constexpr std::uint32_t kLayerGhost = 0x02u;
constexpr std::uint32_t kLayerTrigger = 0x04u;
constexpr std::uint32_t kLayerPickup = 0x08u;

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

// Procedural 24x24 9-Slice UI frame texture with crisp 6px beveled border
std::shared_ptr<engine::renderer::Texture2D> CreateNineSliceFrameTexture() {
  constexpr int kS = 24;
  std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kS * kS * 4), 0);
  for (int y = 0; y < kS; ++y) {
    for (int x = 0; x < kS; ++x) {
      const bool outer = (x == 0 || y == 0 || x == kS - 1 || y == kS - 1);
      const bool rim = (x < 4 || y < 4 || x >= kS - 4 || y >= kS - 4);
      std::uint8_t r = 24, g = 30, b = 46, a = 225;
      if (outer) {
        r = 120;
        g = 210;
        b = 255;
        a = 255;
      } else if (rim) {
        r = 58;
        g = 76;
        b = 112;
        a = 245;
      }
      const std::size_t idx =
          static_cast<std::size_t>((y * kS + x) * 4);
      pixels[idx + 0] = r;
      pixels[idx + 1] = g;
      pixels[idx + 2] = b;
      pixels[idx + 3] = a;
    }
  }
  engine::renderer::TextureSpecification spec;
  spec.width = kS;
  spec.height = kS;
  spec.format = engine::renderer::TextureFormat::RGBA8;
  spec.generate_mips = false;
  auto tex = engine::renderer::Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size()));
  return tex;
}

}  // namespace

int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    }
  }

  engine::platform::WindowProps props;
  props.title = "Agentic Game Engine - Milestone 13 UI, Physics & Camera2D Demo";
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
      ResolveAssetPath("thirdparty/fonts/Quicksand-Regular.ttf"), 16);
  auto nine_slice_tex = CreateNineSliceFrameTexture();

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

  // Build world (1600 x 1000)
  engine::ecs::Registry registry;

  const auto player = registry.CreateEntity();
  registry.AddComponent<engine::ecs::TagComponent>(player, "Hero");
  registry.AddComponent<engine::ecs::Transform2DComponent>(
      player, engine::math::Vector2(420.0f, 480.0f));
  registry.AddComponent<engine::ecs::RigidBody2DComponent>(
      player, engine::math::Vector2(0.0f, 0.0f), 0.0f, 0.0f, false);
  registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
      player, engine::math::Vector2(36.0f, 36.0f),
      engine::math::Vector2(0.0f, 0.0f), false, kLayerSolid,
      kLayerSolid | kLayerTrigger | kLayerPickup);

  auto add_box = [&](const std::string& tag, float x, float y, float w, float h,
                     bool is_trigger, std::uint32_t layer,
                     std::uint32_t mask) {
    const auto e = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(e, tag);
    registry.AddComponent<engine::ecs::Transform2DComponent>(
        e, engine::math::Vector2(x, y));
    registry.AddComponent<engine::ecs::BoxCollider2DComponent>(
        e, engine::math::Vector2(w, h), engine::math::Vector2(0.0f, 0.0f),
        is_trigger, layer, mask);
    return e;
  };

  // Arena outer walls (layer Solid)
  add_box("WallBottom", 0.0f, 0.0f, 1600.0f, 32.0f, false, kLayerSolid, 0xFFu);
  add_box("WallTop", 0.0f, 968.0f, 1600.0f, 32.0f, false, kLayerSolid, 0xFFu);
  add_box("WallLeft", 0.0f, 32.0f, 32.0f, 936.0f, false, kLayerSolid, 0xFFu);
  add_box("WallRight", 1568.0f, 32.0f, 32.0f, 936.0f, false, kLayerSolid, 0xFFu);

  // Solid pillars + Ghost barrier (layer Ghost)
  add_box("PillarA", 650.0f, 340.0f, 80.0f, 220.0f, false, kLayerSolid, 0xFFu);
  add_box("PillarB", 1050.0f, 480.0f, 140.0f, 90.0f, false, kLayerSolid, 0xFFu);
  const auto ghost_wall =
      add_box("GhostBarrier", 860.0f, 260.0f, 36.0f, 420.0f, false, kLayerGhost,
              0xFFu);
  (void)ghost_wall;

  // Trigger zone
  add_box("HealingZone", 200.0f, 380.0f, 150.0f, 150.0f, true, kLayerTrigger,
          kLayerSolid);

  // Pickups detected via OverlapCircle
  add_box("Crystal1", 560.0f, 610.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);
  add_box("Crystal2", 950.0f, 400.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);
  add_box("Crystal3", 1220.0f, 650.0f, 24.0f, 24.0f, true, kLayerPickup, 0u);

  // Camera2D following player
  const auto cam_entity = registry.CreateEntity();
  {
    auto& cam =
        registry.AddComponent<engine::renderer::Camera2DComponent>(cam_entity);
    cam.position = {420.0f, 480.0f};
    cam.viewport_width = static_cast<float>(window->GetWidth());
    cam.viewport_height = static_cast<float>(window->GetHeight());
    cam.target = player;
    cam.follow_smoothing = 7.0f;
    cam.deadzone = {65.0f, 45.0f};
    cam.clamp_to_bounds = true;
    cam.bounds_min = {0.0f, 0.0f};
    cam.bounds_max = {1600.0f, 1000.0f};
    cam.zoom = 1.0f;
  }

  // Event log fed by PHYS-02 enter/exit callbacks
  std::deque<std::string> event_log;
  auto push_event = [&](const std::string& msg) {
    event_log.push_back(msg);
    while (event_log.size() > 4) {
      event_log.pop_front();
    }
  };
  push_event("Move with WASD, aim laser with mouse, SPACE for camera shake!");

  bool in_heal_zone = false;
  registry.Events().Subscribe(
      player, "trigger_enter", [&](engine::ecs::EntityEvent& ev) {
        in_heal_zone = true;
        push_event("trigger_enter (entity #" + ev.payload + ")");
      });
  registry.Events().Subscribe(
      player, "trigger_exit", [&](engine::ecs::EntityEvent& ev) {
        in_heal_zone = false;
        push_event("trigger_exit (entity #" + ev.payload + ")");
      });
  registry.Events().Subscribe(
      player, "collision_enter", [&](engine::ecs::EntityEvent& ev) {
        push_event("collision_enter (entity #" + ev.payload + ")");
      });

  engine::ui::UIContext ui;
  float hero_hp = 0.65f;
  bool pass_ghost_wall = true;
  std::string player_name = "Hero";

  engine::core::Clock clock;
  int frame = 0;

  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = clock.Tick().GetSeconds();
    Input::Update();

    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());

    // Focus nav
    if (Input::IsActionJustPressed("focus_next")) {
      ui.FocusNext();
    }
    if (Input::IsActionJustPressed("activate")) {
      ui.ActivateFocused();
    }

    auto& cam =
        registry.GetComponent<engine::renderer::Camera2DComponent>(cam_entity);
    cam.viewport_width = w;
    cam.viewport_height = h;
    if (Input::IsActionJustPressed("shake")) {
      cam.AddTrauma(0.85f);
    }

    // Only move hero when TextInput is not focused
    auto& rb = registry.GetComponent<engine::ecs::RigidBody2DComponent>(player);
    if (ui.GetFocusedId() != "name_input") {
      float vx = 0.0f;
      float vy = 0.0f;
      if (Input::IsActionPressed("left")) vx -= 260.0f;
      if (Input::IsActionPressed("right")) vx += 260.0f;
      if (Input::IsActionPressed("up")) vy += 260.0f;
      if (Input::IsActionPressed("down")) vy -= 260.0f;
      rb.velocity = {vx, vy};
    } else {
      rb.velocity = {0.0f, 0.0f};
    }

    // Update ghost collision mask from Toggle widget
    auto& pcol =
        registry.GetComponent<engine::ecs::BoxCollider2DComponent>(player);
    pcol.mask = kLayerSolid | kLayerTrigger | kLayerPickup |
                (pass_ghost_wall ? 0u : kLayerGhost);

    engine::physics::StepPhysics2D(registry, dt);
    engine::renderer::Camera2DSystem::Update(registry, dt);

    if (in_heal_zone) {
      hero_hp = std::min(1.0f, hero_hp + 0.25f * dt);
    }

    // Spatial queries: Raycast2D toward mouse + OverlapCircle pickup radar
    const auto& ptf =
        registry.GetComponent<engine::ecs::Transform2DComponent>(player);
    const engine::math::Vector2 player_center(ptf.position.x + 18.0f,
                                              ptf.position.y + 18.0f);
    const auto raw_mouse = Input::GetMousePosition();
    const engine::math::Vector2 screen_mouse(raw_mouse.x, h - raw_mouse.y);
    const auto world_mouse =
        engine::renderer::Camera2DSystem::ScreenToWorld(cam, screen_mouse);
    const engine::math::Vector2 ray_dir(world_mouse.x - player_center.x,
                                        world_mouse.y - player_center.y);
    const auto ray_hit = engine::physics::Raycast2D(
        registry, player_center, ray_dir, 420.0f, kLayerSolid | kLayerGhost,
        player);
    const auto nearby_pickups = engine::physics::OverlapCircle(
        registry, player_center, 130.0f, kLayerPickup);

    // --- Pass 1: World space (with Camera2D ViewProjection!) ---
    engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                                 window->GetHeight());
    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.07f, 0.09f, 0.14f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    engine::renderer::PrimitiveRenderer::ResetStats();
    engine::renderer::PrimitiveRenderer::BeginBatch(
        engine::renderer::Camera2DSystem::GetViewProjection(cam));

    // Subtle world grid
    for (float gx = 0.0f; gx <= 1600.0f; gx += 100.0f) {
      engine::renderer::PrimitiveRenderer::DrawLine(
          {gx, 0.0f}, {gx, 1000.0f},
          engine::renderer::Color(0.14f, 0.17f, 0.24f, 0.6f), 1.0f);
    }
    for (float gy = 0.0f; gy <= 1000.0f; gy += 100.0f) {
      engine::renderer::PrimitiveRenderer::DrawLine(
          {0.0f, gy}, {1600.0f, gy},
          engine::renderer::Color(0.14f, 0.17f, 0.24f, 0.6f), 1.0f);
    }

    // Draw all world colliders
    registry
        .GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::BoxCollider2DComponent>()
        .Each([&](engine::ecs::EntityId eid,
                  const engine::ecs::Transform2DComponent& tf,
                  const engine::ecs::BoxCollider2DComponent& bc) {
          if (eid == player) {
            return;
          }
          engine::renderer::Color col(0.28f, 0.34f, 0.45f, 1.0f);
          if (bc.layer == kLayerGhost) {
            col = pass_ghost_wall
                      ? engine::renderer::Color(0.45f, 0.35f, 0.85f, 0.38f)
                      : engine::renderer::Color(0.65f, 0.30f, 0.95f, 0.92f);
          } else if (bc.layer == kLayerTrigger) {
            col = in_heal_zone
                      ? engine::renderer::Color(0.20f, 0.85f, 0.45f, 0.42f)
                      : engine::renderer::Color(0.20f, 0.65f, 0.40f, 0.22f);
          } else if (bc.layer == kLayerPickup) {
            const bool detected =
                std::find(nearby_pickups.begin(), nearby_pickups.end(), eid) !=
                nearby_pickups.end();
            col = detected
                      ? engine::renderer::Color(1.0f, 0.92f, 0.25f, 1.0f)
                      : engine::renderer::Color(0.25f, 0.65f, 0.85f, 0.85f);
          }
          engine::renderer::PrimitiveRenderer::DrawQuad(
              tf.position.x + bc.offset.x, tf.position.y + bc.offset.y,
              bc.size.x, bc.size.y, col);
        });

    // OverlapCircle aura
    engine::renderer::PrimitiveRenderer::DrawCircle(
        player_center, 130.0f,
        engine::renderer::Color(0.25f, 0.85f, 1.0f, 0.10f));

    // Raycast laser & hit normal
    const float rlen = std::sqrt(ray_dir.x * ray_dir.x + ray_dir.y * ray_dir.y);
    const engine::math::Vector2 ray_end =
        ray_hit.hit
            ? ray_hit.point
            : (rlen > 1e-4f
                   ? engine::math::Vector2(
                         player_center.x + (ray_dir.x / rlen) * 420.0f,
                         player_center.y + (ray_dir.y / rlen) * 420.0f)
                   : player_center);
    engine::renderer::PrimitiveRenderer::DrawLine(
        player_center, ray_end,
        ray_hit.hit ? engine::renderer::Color(1.0f, 0.30f, 0.25f, 0.95f)
                    : engine::renderer::Color(0.35f, 0.90f, 1.0f, 0.7f),
        2.5f);
    if (ray_hit.hit) {
      engine::renderer::PrimitiveRenderer::DrawCircle(
          ray_hit.point, 6.0f, engine::renderer::Color(1.0f, 0.9f, 0.2f, 1.0f));
      engine::renderer::PrimitiveRenderer::DrawLine(
          ray_hit.point,
          {ray_hit.point.x + ray_hit.normal.x * 24.0f,
           ray_hit.point.y + ray_hit.normal.y * 24.0f},
          engine::renderer::Color(0.2f, 1.0f, 0.4f, 1.0f), 2.5f);
    }

    // Player & Camera Deadzone box
    engine::renderer::PrimitiveRenderer::DrawQuad(
        ptf.position.x, ptf.position.y, 36.0f, 36.0f,
        engine::renderer::Color(0.20f, 0.88f, 0.98f, 1.0f));
    engine::renderer::PrimitiveRenderer::DrawRectOutline(
        cam.position.x - cam.deadzone.x, cam.position.y - cam.deadzone.y,
        cam.deadzone.x * 2.0f, cam.deadzone.y * 2.0f,
        engine::renderer::Color(1.0f, 0.85f, 0.25f, 0.35f), 1.5f);

    engine::renderer::PrimitiveRenderer::EndBatch();

    // --- Pass 2: Screen-space Anchored UI (UI-02) ---
    engine::renderer::PrimitiveRenderer::BeginBatch(w, h);
    ui.BeginFrame(h);

    const engine::ui::Rect viewport{0.0f, 0.0f, w, h};
    const auto top_left = engine::ui::AnchorRect(
        viewport, engine::ui::Anchor::TopLeft, {310.0f, 138.0f}, {0, 0}, 14.0f);
    ui.NineSlicePanel(top_left, nine_slice_tex, {6, 6, 6, 6});

    ui.Label(player_name + "  (M13 UI/Physics/Camera)",
             {top_left.x + 14.0f, top_left.y + 108.0f}, font,
             engine::renderer::Color(0.35f, 0.92f, 1.0f, 1.0f));
    ui.ProgressBar({top_left.x + 14.0f, top_left.y + 76.0f, 280.0f, 20.0f},
                   hero_hp);
    ui.Label("OverlapCircle Pickups: " + std::to_string(nearby_pickups.size()) +
                 " | Ray: " + (ray_hit.hit ? "HIT" : "MISS"),
             {top_left.x + 14.0f, top_left.y + 44.0f}, font);
    ui.Label("[SPACE] Shake | [TAB/ENTER] UI Focus",
             {top_left.x + 14.0f, top_left.y + 16.0f}, font,
             engine::renderer::Color(1.0f, 0.82f, 0.35f, 1.0f));

    // TopRight interactive controls panel
    const auto top_right =
        engine::ui::AnchorRect(viewport, engine::ui::Anchor::TopRight,
                               {270.0f, 176.0f}, {0, 0}, 14.0f);
    ui.NineSlicePanel(top_right, nine_slice_tex, {6, 6, 6, 6});

    ui.Slider("zoom_slider",
              {top_right.x + 14.0f, top_right.y + 132.0f, 242.0f, 26.0f},
              &cam.zoom, 0.6f, 2.0f, "Zoom", font);
    ui.Toggle("ghost_toggle",
              {top_right.x + 14.0f, top_right.y + 94.0f, 242.0f, 28.0f},
              &pass_ghost_wall, "Pass Ghost", font);
    ui.TextInput("name_input",
                 {top_right.x + 14.0f, top_right.y + 54.0f, 242.0f, 28.0f},
                 &player_name, 16, font);
    if (ui.Button("shake_btn",
                  {top_right.x + 14.0f, top_right.y + 14.0f, 242.0f, 28.0f},
                  "Trigger Camera Shake", font)) {
      cam.AddTrauma(0.9f);
    }

    // BottomCenter event feed
    const auto bottom_bar =
        engine::ui::AnchorRect(viewport, engine::ui::Anchor::BottomCenter,
                               {560.0f, 92.0f}, {0, 0}, 12.0f);
    ui.NineSlicePanel(bottom_bar, nine_slice_tex, {6, 6, 6, 6});
    float ly = bottom_bar.y + 68.0f;
    for (auto it = event_log.rbegin(); it != event_log.rend(); ++it) {
      ui.Label(*it, {bottom_bar.x + 14.0f, ly}, font);
      ly -= 18.0f;
    }

    ui.EndFrame();
    engine::renderer::PrimitiveRenderer::EndBatch();

    window->OnUpdate();
    ++frame;
  }

  engine::physics::ResetPhysicsContacts(registry);
  engine::core::AssetManager::Clear();
  engine::renderer::PrimitiveRenderer::Shutdown();
  std::cout << "Milestone 13 demo completed (" << frame << " frames)."
            << std::endl;
  return 0;
}
