#ifndef NANOMMO_CLIENT_FIGURES_TOPPLE_H_
#define NANOMMO_CLIENT_FIGURES_TOPPLE_H_

#include <raylib.h>

namespace nanommo {

/// A tower that fell.
struct Topple {
  /// Where the top lands, in meters from the foot, and in seconds after it
  /// starts to fall.
  static constexpr float kOut = 3.5f;
  static constexpr float kDown = 1.1f;

  Vector3 foot{0.0f, 0.0f, 0.0f};
  /// Of unit length, the way it went.
  Vector3 way{0.0f, 0.0f, 0.0f};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_TOPPLE_H_
