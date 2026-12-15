#ifndef ENGINE_MATH_SPATIAL_HASH_H_
#define ENGINE_MATH_SPATIAL_HASH_H_

#include <cmath>
#include <cstdint>

namespace engine::math {

/**
 * @brief Deterministic stateless 2D integer spatial hash.
 */
inline std::uint32_t Hash2D(int x, int y, std::uint32_t seed = 0u) {
  std::uint32_t h = (static_cast<std::uint32_t>(x) * 0x9E3779B1u) ^
                    (static_cast<std::uint32_t>(y) * 0x85EBCA77u) ^
                    ((seed + 0x27D4EB2Du) * 0xC2B2AE3Du);
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

/**
 * @brief Deterministic 2D integer hash mapped uniformly to [0.0f, 1.0f).
 */
inline float Hash2DFloat01(int x, int y, std::uint32_t seed = 0u) {
  constexpr float kInv2Pow24 = 1.0f / 16777216.0f;
  return static_cast<float>(Hash2D(x, y, seed) >> 8) * kInv2Pow24;
}

/**
 * @brief Smooth 2D lattice value noise using quintic interpolation, returning [0.0f, 1.0f].
 */
inline float ValueNoise2D(float x, float y, std::uint32_t seed = 0u) {
  const float fx_floor = std::floor(x);
  const float fy_floor = std::floor(y);
  const int ix = static_cast<int>(fx_floor);
  const int iy = static_cast<int>(fy_floor);

  const float fx = x - fx_floor;
  const float fy = y - fy_floor;

  auto fade = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
  const float u = fade(fx);
  const float v = fade(fy);

  const float v00 = Hash2DFloat01(ix, iy, seed);
  const float v10 = Hash2DFloat01(ix + 1, iy, seed);
  const float v01 = Hash2DFloat01(ix, iy + 1, seed);
  const float v11 = Hash2DFloat01(ix + 1, iy + 1, seed);

  const float nx0 = v00 + (v10 - v00) * u;
  const float nx1 = v01 + (v11 - v01) * u;
  return nx0 + (nx1 - nx0) * v;
}

}  // namespace engine::math

#endif  // ENGINE_MATH_SPATIAL_HASH_H_
