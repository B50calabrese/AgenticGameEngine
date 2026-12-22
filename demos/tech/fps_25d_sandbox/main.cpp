#include "engine/app/application.h"
#include "engine/assets/asset_manager.h"
#include "engine/input/input.h"
#include "engine/math/math_utils.h"
#include "engine/render25d.h"
#include "engine/renderer/draw2d/font.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/renderer/hal/render_command.h"
#include "engine/renderer/hal/texture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <sstream>
#include <vector>

namespace {

using engine::app::AppConfig;
using engine::app::Application;
using engine::input::Input;
using engine::input::KeyCode;
using engine::math::Vector2;
using engine::math::Vector3;
using engine::renderer::draw2d::Color;
using engine::renderer::draw2d::Font;
using engine::renderer::draw2d::PrimitiveRenderer;
using engine::renderer::hal::Texture2D;
using engine::renderer::hal::TextureFilter;
using engine::renderer::hal::TextureFormat;
using engine::renderer::hal::TextureSpecification;
using engine::renderer::hal::TextureWrap;
using engine::renderer::render25d::BillboardMode;
using engine::renderer::render25d::BillboardRenderer;
using engine::renderer::render25d::Camera3D;
using engine::renderer::render25d::FogConfig;
using engine::renderer::render25d::StaticMesh3D;

std::uint32_t PackRgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
  return (static_cast<std::uint32_t>(a) << 24) | (static_cast<std::uint32_t>(b) << 16) |
         (static_cast<std::uint32_t>(g) << 8) | static_cast<std::uint32_t>(r);
}

std::shared_ptr<Texture2D> MakeTexture(std::uint32_t w, std::uint32_t h,
                                       const std::vector<std::uint32_t>& pixels, TextureWrap wrap,
                                       TextureFilter filter) {
  TextureSpecification spec;
  spec.width = w;
  spec.height = h;
  spec.format = TextureFormat::RGBA8;
  spec.generate_mips = false;
  spec.wrap = wrap;
  spec.filter = filter;
  auto tex = Texture2D::Create(spec);
  if (tex) {
    tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size() * sizeof(std::uint32_t)));
  }
  return tex;
}

std::shared_ptr<Texture2D> CreateFloorTexture() {
  constexpr std::uint32_t kSize = 32;
  std::vector<std::uint32_t> pixels(kSize * kSize);
  for (std::uint32_t y = 0; y < kSize; ++y) {
    for (std::uint32_t x = 0; x < kSize; ++x) {
      const bool checker = ((x / 16) + (y / 16)) % 2 == 0;
      const bool grout = (x % 16 == 0) || (y % 16 == 0);
      if (grout) {
        pixels[y * kSize + x] = PackRgba(44, 48, 56, 255);
      } else if (checker) {
        pixels[y * kSize + x] = PackRgba(92, 98, 110, 255);
      } else {
        pixels[y * kSize + x] = PackRgba(74, 80, 92, 255);
      }
    }
  }
  return MakeTexture(kSize, kSize, pixels, TextureWrap::kRepeat, TextureFilter::kNearest);
}

std::shared_ptr<Texture2D> CreateBrickTexture() {
  constexpr std::uint32_t kSize = 32;
  std::vector<std::uint32_t> pixels(kSize * kSize);
  for (std::uint32_t y = 0; y < kSize; ++y) {
    const std::uint32_t row = y / 8;
    const std::uint32_t x_shift = (row % 2 == 0) ? 0 : 8;
    for (std::uint32_t x = 0; x < kSize; ++x) {
      const bool mortar = (y % 8 == 0) || (((x + x_shift) % 16) == 0);
      if (mortar) {
        pixels[y * kSize + x] = PackRgba(62, 58, 56, 255);
      } else {
        const std::uint32_t shade = ((row * 7 + ((x + x_shift) / 16) * 13) % 18);
        pixels[y * kSize + x] = PackRgba(static_cast<std::uint8_t>(128 + shade),
                                         static_cast<std::uint8_t>(78 + shade / 2), 68, 255);
      }
    }
  }
  return MakeTexture(kSize, kSize, pixels, TextureWrap::kRepeat, TextureFilter::kNearest);
}

std::shared_ptr<Texture2D> CreateWoodTexture() {
  constexpr std::uint32_t kSize = 32;
  std::vector<std::uint32_t> pixels(kSize * kSize);
  for (std::uint32_t y = 0; y < kSize; ++y) {
    for (std::uint32_t x = 0; x < kSize; ++x) {
      const bool seam = (y % 8 == 0);
      if (seam) {
        pixels[y * kSize + x] = PackRgba(58, 38, 24, 255);
      } else {
        const int grain = static_cast<int>((x * 5 + y * 11) % 16) - 8;
        pixels[y * kSize + x] = PackRgba(static_cast<std::uint8_t>(138 + grain),
                                         static_cast<std::uint8_t>(96 + grain / 2), 58, 255);
      }
    }
  }
  return MakeTexture(kSize, kSize, pixels, TextureWrap::kRepeat, TextureFilter::kNearest);
}

std::shared_ptr<Texture2D> CreateSentinelTexture() {
  constexpr std::uint32_t kW = 32;
  constexpr std::uint32_t kH = 64;
  std::vector<std::uint32_t> pixels(kW * kH, PackRgba(0, 0, 0, 0));
  for (std::uint32_t y = 0; y < kH; ++y) {
    for (std::uint32_t x = 0; x < kW; ++x) {
      const int dx = static_cast<int>(x) - 16;
      const bool base = (y >= 2 && y < 10 && std::abs(dx) <= 10);
      const bool torso = (y >= 10 && y < 44 && std::abs(dx) <= 7);
      const bool shoulders = (y >= 34 && y < 42 && std::abs(dx) <= 12);
      const bool head = (y >= 44 && y < 58 && std::abs(dx) <= 6);
      const bool visor = (y >= 50 && y < 54 && std::abs(dx) <= 4);
      const bool core = (y >= 25 && y < 32 && std::abs(dx) <= 2);

      if (visor) {
        pixels[y * kW + x] = PackRgba(80, 240, 255, 255);
      } else if (core) {
        pixels[y * kW + x] = PackRgba(255, 196, 70, 255);
      } else if (head || shoulders || torso || base) {
        const bool edge = (std::abs(dx) == 6 && head) || (std::abs(dx) == 7 && torso && !shoulders);
        pixels[y * kW + x] = edge ? PackRgba(35, 45, 65, 255) : PackRgba(72, 118, 168, 255);
      }
    }
  }
  return MakeTexture(kW, kH, pixels, TextureWrap::kClampToEdge, TextureFilter::kNearest);
}

std::shared_ptr<Texture2D> CreateOrbTexture() {
  constexpr std::uint32_t kSize = 32;
  std::vector<std::uint32_t> pixels(kSize * kSize, PackRgba(0, 0, 0, 0));
  for (std::uint32_t y = 0; y < kSize; ++y) {
    for (std::uint32_t x = 0; x < kSize; ++x) {
      const float dx = (static_cast<float>(x) + 0.5f) / kSize * 2.0f - 1.0f;
      const float dy = (static_cast<float>(y) + 0.5f) / kSize * 2.0f - 1.0f;
      const float dist = std::sqrt(dx * dx + dy * dy);
      if (dist <= 1.0f) {
        const float glow = 1.0f - dist;
        const std::uint8_t a = static_cast<std::uint8_t>(std::min(1.0f, glow * 1.4f) * 235.0f);
        const std::uint8_t r = static_cast<std::uint8_t>(120.0f + glow * 135.0f);
        const std::uint8_t g = static_cast<std::uint8_t>(180.0f + glow * 75.0f);
        const std::uint8_t b = 255;
        pixels[y * kSize + x] = PackRgba(r, g, b, a);
      }
    }
  }
  return MakeTexture(kSize, kSize, pixels, TextureWrap::kClampToEdge, TextureFilter::kLinear);
}

std::shared_ptr<Texture2D> CreateViewmodelTexture() {
  constexpr std::uint32_t kSize = 64;
  std::vector<std::uint32_t> pixels(kSize * kSize, PackRgba(0, 0, 0, 0));
  for (std::uint32_t y = 0; y < kSize; ++y) {
    for (std::uint32_t x = 0; x < kSize; ++x) {
      const bool grip = (x >= 28 && x < 46 && y < 30);
      const bool body = (x >= 22 && x < 48 && y >= 22 && y < 44);
      const bool barrel = (x >= 16 && x < 30 && y >= 32 && y < 42);
      const bool stripe = (x >= 24 && x < 44 && y >= 35 && y < 38);
      const bool hand = (x >= 32 && x < 54 && y < 22);
      if (stripe) {
        pixels[y * kSize + x] = PackRgba(90, 230, 255, 255);
      } else if (hand) {
        pixels[y * kSize + x] = PackRgba(210, 165, 130, 255);
      } else if (barrel) {
        pixels[y * kSize + x] = PackRgba(68, 76, 88, 255);
      } else if (body) {
        pixels[y * kSize + x] = PackRgba(95, 106, 122, 255);
      } else if (grip) {
        pixels[y * kSize + x] = PackRgba(52, 56, 66, 255);
      }
    }
  }
  return MakeTexture(kSize, kSize, pixels, TextureWrap::kClampToEdge, TextureFilter::kNearest);
}

class Fps25DSandboxApp final : public Application {
 public:
  explicit Fps25DSandboxApp(AppConfig config)
      : Application(config), interactive_capture_(config.max_frames < 0) {}

 protected:
  void OnInit() override {
    floor_tex_ = CreateFloorTexture();
    brick_tex_ = CreateBrickTexture();
    wood_tex_ = CreateWoodTexture();
    sentinel_tex_ = CreateSentinelTexture();
    orb_tex_ = CreateOrbTexture();
    viewmodel_tex_ = CreateViewmodelTexture();
    font_ = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 18);

    BuildLevelGeometry();
    billboards_.Initialize();

    fog_.enabled = true;
    fog_.color = Color(0.07f, 0.08f, 0.12f, 1.0f);
    fog_.start = 10.0f;
    fog_.end = 30.0f;

    camera_.SetPosition({player_x_, feet_y_ + kEyeHeight, player_z_});
    camera_.SetRotation(0.0f, 0.0f);

    Input::BindAction("toggle_capture", {KeyCode::Escape});
    Input::BindAction("jump", {KeyCode::Space});
    if (interactive_capture_) {
      Input::SetMouseCaptured(true);
    }
  }

  void OnUpdate(float dt) override {
    elapsed_ += dt;
    if (dt > 1e-4f) {
      const float inst_fps = 1.0f / dt;
      smoothed_fps_ = (smoothed_fps_ <= 0.0f) ? inst_fps : (smoothed_fps_ * 0.9f + inst_fps * 0.1f);
    }

    if (Input::IsActionJustPressed("toggle_capture")) {
      Input::SetMouseCaptured(!Input::IsMouseCaptured());
    }

    if (Input::IsMouseCaptured()) {
      const Vector2 delta = Input::GetMouseDelta();
      constexpr float kSensitivity = 0.0025f;
      camera_.Rotate(delta.x * kSensitivity, -delta.y * kSensitivity);
    }

    // Grounded 2.5D movement using Camera3D::GetFlatForward() and GetRight().
    const Vector3 fwd = camera_.GetFlatForward();
    const Vector3 right = camera_.GetRight();
    Vector3 move(0.0f, 0.0f, 0.0f);
    if (Input::IsKeyPressed(KeyCode::W)) {
      move += fwd;
    }
    if (Input::IsKeyPressed(KeyCode::S)) {
      move -= fwd;
    }
    if (Input::IsKeyPressed(KeyCode::D)) {
      move += right;
    }
    if (Input::IsKeyPressed(KeyCode::A)) {
      move -= right;
    }

    constexpr float kMoveSpeed = 6.0f;
    bool moving = false;
    if (move.LengthSquared() > 1e-6f) {
      move.Normalize();
      moving = true;
      const float next_x = std::clamp(player_x_ + move.x * kMoveSpeed * dt, -9.2f, 9.2f);
      const float next_z = std::clamp(player_z_ + move.z * kMoveSpeed * dt, -11.2f, 9.2f);

      // Block crossing under the balcony front wall except at the ramp opening or from above.
      const bool entering_balcony_wall = (player_z_ > -5.5f && next_z <= -5.5f);
      const bool on_ramp_x = (next_x >= 5.5f && next_x <= 9.5f);
      if (entering_balcony_wall && feet_y_ < 1.8f && !on_ramp_x) {
        player_x_ = next_x;
      } else {
        player_x_ = next_x;
        player_z_ = next_z;
      }
    }

    const float floor_h = SampleFloorHeight(player_x_, player_z_, feet_y_);
    if (on_ground_ && Input::IsActionJustPressed("jump")) {
      vel_y_ = 6.2f;
      on_ground_ = false;
    }

    vel_y_ -= 16.0f * dt;
    feet_y_ += vel_y_ * dt;
    if (feet_y_ <= floor_h) {
      feet_y_ = floor_h;
      vel_y_ = 0.0f;
      on_ground_ = true;
    } else {
      on_ground_ = false;
    }

    if (moving && on_ground_) {
      bob_phase_ += dt * 9.0f;
    }

    camera_.SetPosition({player_x_, feet_y_ + kEyeHeight, player_z_});
  }

  void OnRender(float width, float height) override {
    const float aspect = (height > 0.0f) ? (width / height) : (16.0f / 9.0f);

    // 1. 3D Static Level Geometry (depth test/write ON, back-face culling ON, restored on exit).
    world_mesh_.Draw(camera_, aspect, fog_, true);

    // 2. 3D Billboards (cylindrical ground/balcony sentinels + spherical translucent orbs).
    const float bob = std::sin(elapsed_ * 2.5f) * 0.2f;
    billboards_.Begin(camera_, aspect, fog_);
    billboards_.DrawBillboard(sentinel_tex_, {-4.5f, 1.0f, -2.0f}, {1.0f, 2.0f},
                              {0.0f, 0.0f, 1.0f, 1.0f}, Color::White(), BillboardMode::kCylindrical,
                              false);
    billboards_.DrawBillboard(sentinel_tex_, {3.0f, 1.0f, 2.5f}, {1.0f, 2.0f},
                              {0.0f, 0.0f, 1.0f, 1.0f}, Color(1.0f, 0.85f, 0.85f, 1.0f),
                              BillboardMode::kCylindrical, false);
    billboards_.DrawBillboard(sentinel_tex_, {-6.0f, 3.4f, -9.0f}, {1.0f, 2.0f},
                              {0.0f, 0.0f, 1.0f, 1.0f}, Color(0.85f, 1.0f, 0.9f, 1.0f),
                              BillboardMode::kCylindrical, false);
    billboards_.DrawBillboard(orb_tex_, {0.0f, 1.35f + bob, -1.5f}, {0.9f, 0.9f},
                              {0.0f, 0.0f, 1.0f, 1.0f}, Color(0.75f, 0.92f, 1.0f, 0.9f),
                              BillboardMode::kSpherical, true);
    billboards_.DrawBillboard(orb_tex_, {0.0f, 3.8f - bob, -7.5f}, {1.1f, 1.1f},
                              {0.0f, 0.0f, 1.0f, 1.0f}, Color(1.0f, 0.8f, 0.55f, 0.85f),
                              BillboardMode::kSpherical, true);
    billboards_.End();

    // 3. 2D Viewmodel & HUD Overlay (depth test is cleanly OFF after billboards_.End()).
    PrimitiveRenderer::BeginBatch(width, height, false);

    // Bottom-right dummy weapon/hand viewmodel with gentle walk bob.
    const float bob_x = std::cos(bob_phase_ * 0.5f) * 6.0f;
    const float bob_y = std::abs(std::sin(bob_phase_)) * 8.0f;
    PrimitiveRenderer::DrawTexturedQuad({width - 240.0f + bob_x, -12.0f - bob_y}, {220.0f, 220.0f},
                                        viewmodel_tex_, Color::White());

    // Center crosshair.
    const float cx = width * 0.5f;
    const float cy = height * 0.5f;
    PrimitiveRenderer::DrawQuad({cx - 10.0f, cy - 1.5f}, {20.0f, 3.0f},
                                Color(0.9f, 1.0f, 0.95f, 0.9f));
    PrimitiveRenderer::DrawQuad({cx - 1.5f, cy - 10.0f}, {3.0f, 20.0f},
                                Color(0.9f, 1.0f, 0.95f, 0.9f));

    // Top-left HUD panel.
    PrimitiveRenderer::DrawQuad({16.0f, height - 104.0f}, {440.0f, 88.0f},
                                Color(0.05f, 0.07f, 0.11f, 0.72f));
    if (font_) {
      std::ostringstream oss;
      oss << std::fixed << std::setprecision(1) << "FPS: " << smoothed_fps_ << "  Pos: ("
          << player_x_ << ", " << feet_y_ << ", " << player_z_ << ")";
      font_->DrawString(oss.str(), {28.0f, height - 42.0f}, Color::White());
      font_->DrawString(std::string("Mouse Capture: ") + (Input::IsMouseCaptured() ? "ON" : "OFF") +
                            "  [ESC] Toggle  [WASD] Move  [SPACE] Jump",
                        {28.0f, height - 74.0f}, Color(0.75f, 0.88f, 1.0f, 1.0f));
    }

    PrimitiveRenderer::EndBatch();
  }

  void OnShutdown() override {
    Input::SetMouseCaptured(false);
    billboards_.Shutdown();
    world_mesh_.Clear();
    floor_tex_.reset();
    brick_tex_.reset();
    wood_tex_.reset();
    sentinel_tex_.reset();
    orb_tex_.reset();
    viewmodel_tex_.reset();
    font_.reset();
  }

 private:
  void BuildLevelGeometry() {
    world_mesh_.Clear();
    // Main ground floor (normal +Y).
    world_mesh_.AddQuad(floor_tex_, {-10.0f, 0.0f, 10.0f}, {10.0f, 0.0f, 10.0f},
                        {10.0f, 0.0f, -12.0f}, {-10.0f, 0.0f, -12.0f}, {0.0f, 0.0f}, {10.0f, 11.0f},
                        Color::White());
    // Ceiling (normal -Y).
    world_mesh_.AddQuad(floor_tex_, {-10.0f, 6.5f, -12.0f}, {10.0f, 6.5f, -12.0f},
                        {10.0f, 6.5f, 10.0f}, {-10.0f, 6.5f, 10.0f}, {0.0f, 0.0f}, {10.0f, 11.0f},
                        Color(0.55f, 0.58f, 0.65f, 1.0f));

    // Outer perimeter walls (inward-facing CCW).
    world_mesh_.AddQuad(brick_tex_, {-10.0f, 0.0f, -12.0f}, {10.0f, 0.0f, -12.0f},
                        {10.0f, 6.5f, -12.0f}, {-10.0f, 6.5f, -12.0f}, {0.0f, 0.0f},
                        {10.0f, 3.25f});
    world_mesh_.AddQuad(brick_tex_, {10.0f, 0.0f, 10.0f}, {-10.0f, 0.0f, 10.0f},
                        {-10.0f, 6.5f, 10.0f}, {10.0f, 6.5f, 10.0f}, {0.0f, 0.0f}, {10.0f, 3.25f});
    world_mesh_.AddQuad(brick_tex_, {-10.0f, 0.0f, 10.0f}, {-10.0f, 0.0f, -12.0f},
                        {-10.0f, 6.5f, -12.0f}, {-10.0f, 6.5f, 10.0f}, {0.0f, 0.0f},
                        {11.0f, 3.25f});
    world_mesh_.AddQuad(brick_tex_, {10.0f, 0.0f, -12.0f}, {10.0f, 0.0f, 10.0f},
                        {10.0f, 6.5f, 10.0f}, {10.0f, 6.5f, -12.0f}, {0.0f, 0.0f}, {11.0f, 3.25f});

    // Raised north balcony (y = 2.4, z in [-12, -6], x in [-10, 10]).
    world_mesh_.AddQuad(wood_tex_, {-10.0f, 2.4f, -6.0f}, {10.0f, 2.4f, -6.0f},
                        {10.0f, 2.4f, -12.0f}, {-10.0f, 2.4f, -12.0f}, {0.0f, 0.0f}, {10.0f, 3.0f});
    // Balcony front wall left of ramp (x in [-10, 5.5], normal +Z).
    world_mesh_.AddQuad(brick_tex_, {-10.0f, 0.0f, -6.0f}, {5.5f, 0.0f, -6.0f}, {5.5f, 2.4f, -6.0f},
                        {-10.0f, 2.4f, -6.0f}, {0.0f, 0.0f}, {7.75f, 1.2f});

    // Connecting ramp (x in [5.5, 9.5], z=0 y=0 rising to z=-6 y=2.4).
    world_mesh_.AddQuad(wood_tex_, {5.5f, 0.0f, 0.0f}, {9.5f, 0.0f, 0.0f}, {9.5f, 2.4f, -6.0f},
                        {5.5f, 2.4f, -6.0f}, {0.0f, 0.0f}, {2.0f, 3.2f});
    // Ramp inner side wall (x = 5.5, normal -X).
    world_mesh_.AddTriangle(brick_tex_,
                            {{5.5f, 0.0f, -6.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
                            {{5.5f, 0.0f, 0.0f}, {3.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
                            {{5.5f, 2.4f, -6.0f}, {0.0f, 1.2f}, {1.0f, 1.0f, 1.0f, 1.0f}});

    // Overhead central bridge (x in [-2, 2], z in [-6, 3], deck y=2.4, underside y=2.05).
    world_mesh_.AddQuad(wood_tex_, {-2.0f, 2.4f, 3.0f}, {2.0f, 2.4f, 3.0f}, {2.0f, 2.4f, -6.0f},
                        {-2.0f, 2.4f, -6.0f}, {0.0f, 0.0f}, {2.0f, 4.5f});
    world_mesh_.AddQuad(wood_tex_, {-2.0f, 2.05f, -6.0f}, {2.0f, 2.05f, -6.0f}, {2.0f, 2.05f, 3.0f},
                        {-2.0f, 2.05f, 3.0f}, {0.0f, 0.0f}, {2.0f, 4.5f},
                        Color(0.65f, 0.65f, 0.65f, 1.0f));
    // Bridge sides and front cap.
    world_mesh_.AddQuad(wood_tex_, {-2.0f, 2.05f, -6.0f}, {-2.0f, 2.05f, 3.0f}, {-2.0f, 2.4f, 3.0f},
                        {-2.0f, 2.4f, -6.0f}, {0.0f, 0.0f}, {4.5f, 0.25f});
    world_mesh_.AddQuad(wood_tex_, {2.0f, 2.05f, 3.0f}, {2.0f, 2.05f, -6.0f}, {2.0f, 2.4f, -6.0f},
                        {2.0f, 2.4f, 3.0f}, {0.0f, 0.0f}, {4.5f, 0.25f});
    world_mesh_.AddQuad(wood_tex_, {-2.0f, 2.05f, 3.0f}, {2.0f, 2.05f, 3.0f}, {2.0f, 2.4f, 3.0f},
                        {-2.0f, 2.4f, 3.0f}, {0.0f, 0.0f}, {2.0f, 0.25f});

    world_mesh_.Upload();
  }

  static float SampleFloorHeight(float x, float z, float current_feet_y) {
    if (z <= -6.0f) {
      return 2.4f;
    }
    if (x >= 5.5f && x <= 9.5f && z >= -6.0f && z <= 0.0f) {
      const float t = -z / 6.0f;
      return t * 2.4f;
    }
    if (current_feet_y >= 1.9f && x >= -2.0f && x <= 2.0f && z >= -6.0f && z <= 3.0f) {
      return 2.4f;
    }
    return 0.0f;
  }

  static constexpr float kEyeHeight = 1.65f;

  bool interactive_capture_ = true;
  float player_x_ = 0.0f;
  float player_z_ = 6.5f;
  float feet_y_ = 0.0f;
  float vel_y_ = 0.0f;
  bool on_ground_ = true;
  float elapsed_ = 0.0f;
  float bob_phase_ = 0.0f;
  float smoothed_fps_ = 0.0f;

  Camera3D camera_;
  FogConfig fog_;
  StaticMesh3D world_mesh_;
  BillboardRenderer billboards_;

  std::shared_ptr<Texture2D> floor_tex_;
  std::shared_ptr<Texture2D> brick_tex_;
  std::shared_ptr<Texture2D> wood_tex_;
  std::shared_ptr<Texture2D> sentinel_tex_;
  std::shared_ptr<Texture2D> orb_tex_;
  std::shared_ptr<Texture2D> viewmodel_tex_;
  std::shared_ptr<Font> font_;
};

}  // namespace

int main(int argc, char** argv) {
  AppConfig config;
  config.title = "AgenticGameEngine — Minimal 2.5D Sandbox";
  config.width = 1280;
  config.height = 720;
  config.vsync = true;
  config.clear_color = Color(0.07f, 0.08f, 0.12f, 1.0f);
  config.max_frames = Application::ParseMaxFrames(argc, argv);

  Fps25DSandboxApp app(config);
  return app.Run();
}
