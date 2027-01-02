#ifndef NANOMMO_COMMON_TERRAIN_HEXAGON_H_
#define NANOMMO_COMMON_TERRAIN_HEXAGON_H_

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "common/terrain/place.h"

namespace nanommo {

/// A regular hexagon around a middle, by the distance from there to the sides.
/// Two sides face along z.
///
/// ```
///      ______
///     /      \        z
///    /   o----\----   |
///    \    `   /       +-- x
///     \____`_/
///            corner, 1.155 times as far as a side
/// ```
struct Hexagon {
  static constexpr float kCorner = 2.0f * std::numbers::inv_sqrt3_v<float>;

  /// Meters from the middle to the sides of the hexagon that a place is on.
  static float Out(float x, float z) {
    constexpr float kHalfSqrt3 = std::numbers::sqrt3_v<float> / 2.0f;
    return std::max(std::abs(z), kHalfSqrt3 * std::abs(x) + std::abs(z) / 2.0f);
  }

  /// Corner k is at 60 k degrees from +x toward +z.
  static std::array<Place, 6> Corners(float side) {
    const float far = side * kCorner;
    return {{{.x = far, .z = 0.0f},
             {.x = far / 2.0f, .z = side},
             {.x = -far / 2.0f, .z = side},
             {.x = -far, .z = 0.0f},
             {.x = -far / 2.0f, .z = -side},
             {.x = far / 2.0f, .z = -side}}};
  }
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_HEXAGON_H_
