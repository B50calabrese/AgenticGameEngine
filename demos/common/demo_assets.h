#ifndef DEMOS_COMMON_DEMO_ASSETS_H_
#define DEMOS_COMMON_DEMO_ASSETS_H_

#include "engine/renderer/hal/texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace demo_assets {

inline std::shared_ptr<engine::renderer::hal::Texture2D> MakeTex(
    std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& pixels) {
  engine::renderer::hal::TextureSpecification spec;
  spec.width = w;
  spec.height = h;
  spec.format = engine::renderer::hal::TextureFormat::RGBA8;
  spec.generate_mips = false;
  auto tex = engine::renderer::hal::Texture2D::Create(spec);
  tex->SetData(pixels.data(), static_cast<std::uint32_t>(pixels.size()));
  return tex;
}

// 4-column x 3-row (128x96) procedural hero sprite sheet:
// Row 0: Idle | Row 1: Run | Row 2: Attack
inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateHeroSpriteSheet() {
  constexpr std::uint32_t kCell = 32;
  constexpr std::uint32_t kCols = 4;
  constexpr std::uint32_t kRows = 3;
  constexpr std::uint32_t kW = kCell * kCols;
  constexpr std::uint32_t kH = kCell * kRows;

  std::vector<std::uint8_t> pixels(kW * kH * 4, 0);
  auto put_px = [&](int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    if (x < 0 || y < 0 || x >= static_cast<int>(kW) || y >= static_cast<int>(kH)) {
      return;
    }
    const std::size_t idx = (static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
  };
  auto fill_rect = [&](int x0, int y0, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                       std::uint8_t a = 255) {
    for (int y = y0; y < y0 + h; ++y) {
      for (int x = x0; x < x0 + w; ++x) {
        put_px(x, y, r, g, b, a);
      }
    }
  };

  for (int row = 0; row < static_cast<int>(kRows); ++row) {
    for (int col = 0; col < static_cast<int>(kCols); ++col) {
      const int ox = col * static_cast<int>(kCell);
      const int oy = row * static_cast<int>(kCell);
      const int bob = (col % 2 == 1) ? 2 : 0;

      std::uint8_t br = 60, bg = 200, bb = 240;
      if (row == 1) {
        br = 60;
        bg = 230;
        bb = 135;
      } else if (row == 2) {
        br = 250;
        bg = 150;
        bb = 45;
      }

      const int stride = (row == 1) ? ((col % 2 == 0) ? 3 : -3) : 0;
      fill_rect(ox + 9 + stride, oy + 4, 5, 8, 45, 55, 75);
      fill_rect(ox + 18 - stride, oy + 4, 5, 8, 45, 55, 75);
      fill_rect(ox + 8, oy + 11 + bob, 16, 11, br, bg, bb);
      fill_rect(ox + 10, oy + 22 + bob, 12, 8, 245, 220, 195);
      fill_rect(ox + 17, oy + 25 + bob, 2, 2, 20, 25, 35);
      fill_rect(ox + 20, oy + 25 + bob, 2, 2, 20, 25, 35);

      if (row == 2) {
        const int reach = 4 + col * 3;
        fill_rect(ox + 23, oy + 12 + col * 2, reach, 5, 255, 245, 140);
      }
    }
  }
  return MakeTex(kW, kH, pixels);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateSlimeSheet() {
  std::vector<std::uint8_t> px(32 * 16 * 4, 0);
  auto put = [&](int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    int i = (y * 32 + x) * 4;
    px[i] = r;
    px[i + 1] = g;
    px[i + 2] = b;
    px[i + 3] = 255;
  };
  for (int f = 0; f < 2; ++f) {
    int ox = f * 16;
    for (int y = 2; y < 14 - f * 2; ++y) {
      for (int x = 2; x < 14; ++x) {
        if (y == 7 && (x == 5 || x == 10)) {
          put(ox + x, y, 20, 20, 30);
        } else {
          put(ox + x, y, 220, 60, 75);
        }
      }
    }
  }
  return MakeTex(32, 16, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateBrazierSheet() {
  std::vector<std::uint8_t> px(32 * 16 * 4, 0);
  auto put = [&](int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    int i = (y * 32 + x) * 4;
    px[i] = r;
    px[i + 1] = g;
    px[i + 2] = b;
    px[i + 3] = 255;
  };
  for (int f = 0; f < 2; ++f) {
    int ox = f * 16;
    for (int y = 2; y < 7; ++y) {
      for (int x = 3; x < 13; ++x) {
        put(ox + x, y, 90, 90, 105);
      }
    }
    for (int y = 7; y < 14 + f; ++y) {
      for (int x = 5; x < 11; ++x) {
        put(ox + x, y, 250, static_cast<std::uint8_t>(120 + (y - 7) * 18), 20);
      }
    }
  }
  return MakeTex(32, 16, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateCrateTex() {
  std::vector<std::uint8_t> px(16 * 16 * 4, 0);
  for (int y = 1; y < 15; ++y) {
    for (int x = 1; x < 15; ++x) {
      int i = (y * 16 + x) * 4;
      bool border = (x == 1 || x == 14 || y == 1 || y == 14 || x == y);
      px[i] = border ? 100 : 155;
      px[i + 1] = border ? 60 : 98;
      px[i + 2] = border ? 30 : 48;
      px[i + 3] = 255;
    }
  }
  return MakeTex(16, 16, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateArrowTex() {
  std::vector<std::uint8_t> px(16 * 8 * 4, 0);
  for (int x = 2; x < 12; ++x) {
    int i = (4 * 16 + x) * 4;
    px[i] = 200;
    px[i + 1] = 170;
    px[i + 2] = 120;
    px[i + 3] = 255;
  }
  for (int y = 2; y < 7; ++y) {
    int i = (y * 16 + 12) * 4;
    px[i] = 220;
    px[i + 1] = 230;
    px[i + 2] = 245;
    px[i + 3] = 255;
  }
  return MakeTex(16, 8, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateRelicTex() {
  std::vector<std::uint8_t> px(16 * 16 * 4, 0);
  for (int y = 3; y < 13; ++y) {
    for (int x = 3; x < 13; ++x) {
      int i = (y * 16 + x) * 4;
      px[i] = 250;
      px[i + 1] = 215;
      px[i + 2] = 40;
      px[i + 3] = 255;
    }
  }
  return MakeTex(16, 16, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateSwordTex() {
  std::vector<std::uint8_t> px(16 * 32 * 4, 0);
  auto put = [&](int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    int i = (y * 16 + x) * 4;
    px[i] = r;
    px[i + 1] = g;
    px[i + 2] = b;
    px[i + 3] = 255;
  };
  for (int y = 2; y < 7; ++y) {
    for (int x = 7; x <= 8; ++x) {
      put(x, y, 130, 75, 35);
    }
  }
  for (int y = 7; y < 9; ++y) {
    for (int x = 4; x <= 11; ++x) {
      put(x, y, 240, 195, 50);
    }
  }
  for (int y = 9; y < 29; ++y) {
    for (int x = 6; x <= 9; ++x) {
      put(x, y, 220, 232, 248);
    }
  }
  return MakeTex(16, 32, px);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateRunningHeroSheet() {
  constexpr std::uint32_t kFrameW = 16;
  constexpr std::uint32_t kFrameH = 16;
  constexpr std::uint32_t kFrames = 4;
  constexpr std::uint32_t kWidth = kFrameW * kFrames;
  constexpr std::uint32_t kHeight = kFrameH;

  std::vector<std::uint8_t> pixels(kWidth * kHeight * 4, 0);
  auto set_px = [&](std::uint32_t x, std::uint32_t y, std::uint8_t r, std::uint8_t g,
                    std::uint8_t b, std::uint8_t a) {
    const std::size_t idx = (y * kWidth + x) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
  };
  auto fill_rect = [&](std::uint32_t ox, std::uint32_t x0, std::uint32_t y0, std::uint32_t w,
                       std::uint32_t h, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    for (std::uint32_t y = y0; y < y0 + h; ++y) {
      for (std::uint32_t x = x0; x < x0 + w; ++x) {
        set_px(ox + x, y, r, g, b, 255);
      }
    }
  };

  for (std::uint32_t f = 0; f < kFrames; ++f) {
    const std::uint32_t ox = f * kFrameW;
    const std::uint32_t bob = (f == 1 || f == 3) ? 1 : 0;

    fill_rect(ox, 4, 12 + bob, 8, 2, 220, 40, 40);
    fill_rect(ox, 5, 14 + bob, 6, 1, 220, 40, 40);
    fill_rect(ox, 5, 9 + bob, 6, 3, 245, 200, 155);
    set_px(ox + 9, 10 + bob, 20, 20, 30, 255);
    fill_rect(ox, 5, 5 + bob, 6, 4, 45, 110, 220);

    if (f == 0) {
      fill_rect(ox, 3, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 11, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 4, 1, 3, 4, 130, 75, 35);
      fill_rect(ox, 9, 2, 3, 3, 130, 75, 35);
    } else if (f == 1 || f == 3) {
      fill_rect(ox, 4, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 10, 6 + bob, 2, 3, 220, 40, 40);
      fill_rect(ox, 6, 1, 4, 4, 130, 75, 35);
    } else {
      fill_rect(ox, 11, 7 + bob, 3, 2, 220, 40, 40);
      fill_rect(ox, 2, 6 + bob, 3, 2, 220, 40, 40);
      fill_rect(ox, 3, 2, 3, 3, 130, 75, 35);
      fill_rect(ox, 10, 1, 3, 4, 130, 75, 35);
    }
  }
  return MakeTex(kWidth, kHeight, pixels);
}

inline std::shared_ptr<engine::renderer::hal::Texture2D> CreateNineSliceFrameTexture() {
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
      const std::size_t idx = static_cast<std::size_t>((y * kS + x) * 4);
      pixels[idx + 0] = r;
      pixels[idx + 1] = g;
      pixels[idx + 2] = b;
      pixels[idx + 3] = a;
    }
  }
  return MakeTex(kS, kS, pixels);
}

}  // namespace demo_assets

#endif  // DEMOS_COMMON_DEMO_ASSETS_H_
