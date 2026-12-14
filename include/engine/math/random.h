#ifndef ENGINE_MATH_RANDOM_H_
#define ENGINE_MATH_RANDOM_H_

#include <cstdint>

namespace engine::math {

/**
 * @brief Lightweight deterministic seeded PRNG (PCG32) with zero global state.
 */
class Random {
 public:
  explicit Random(std::uint64_t seed = 0x853C49E6748FEA9Bull,
                  std::uint64_t stream = 0xDA3E39CB94B95BDBull) {
    Seed(seed, stream);
  }

  void Seed(std::uint64_t seed, std::uint64_t stream = 0xDA3E39CB94B95BDBull) {
    state_ = 0u;
    inc_ = (stream << 1u) | 1u;
    NextUint32();
    state_ += seed;
    NextUint32();
  }

  std::uint32_t NextUint32() {
    const std::uint64_t old_state = state_;
    state_ = old_state * 6364136223846793005ULL + inc_;
    const std::uint32_t xorshifted =
        static_cast<std::uint32_t>(((old_state >> 18u) ^ old_state) >> 27u);
    const std::uint32_t rot = static_cast<std::uint32_t>(old_state >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
  }

  /**
   * @brief Returns a uniformly distributed float in [0.0f, 1.0f).
   */
  float NextFloat() {
    constexpr float kInv24 = 1.0f / 16777216.0f;
    return static_cast<float>(NextUint32() >> 8u) * kInv24;
  }

  /**
   * @brief Returns a uniformly distributed integer in [min_inclusive, max_inclusive].
   */
  int RangeInt(int min_inclusive, int max_inclusive) {
    if (min_inclusive >= max_inclusive) {
      return min_inclusive;
    }
    const std::uint64_t span =
        static_cast<std::uint64_t>(static_cast<std::int64_t>(max_inclusive) -
                                   static_cast<std::int64_t>(min_inclusive)) +
        1ULL;
    const std::uint32_t bound =
        (span > 0xFFFFFFFFULL) ? 0xFFFFFFFFu : static_cast<std::uint32_t>(span);
    const std::uint32_t threshold = (0u - bound) % bound;
    std::uint32_t r = NextUint32();
    while (r < threshold) {
      r = NextUint32();
    }
    return static_cast<int>(static_cast<std::int64_t>(min_inclusive) +
                            static_cast<std::int64_t>(r % bound));
  }

  /**
   * @brief Returns a float in [min_val, max_val).
   */
  float RangeFloat(float min_val, float max_val) {
    if (min_val >= max_val) {
      return min_val;
    }
    return min_val + (max_val - min_val) * NextFloat();
  }

  /**
   * @brief Returns true with probability `probability` clamped cleanly to [0, 1].
   */
  bool Chance(float probability) {
    if (probability <= 0.0f) {
      return false;
    }
    if (probability >= 1.0f) {
      return true;
    }
    return NextFloat() < probability;
  }

 private:
  std::uint64_t state_ = 0u;
  std::uint64_t inc_ = 1u;
};

}  // namespace engine::math

#endif  // ENGINE_MATH_RANDOM_H_
