#ifndef NANOMMO_CLIENT_SCENERY_ARCH_H_
#define NANOMMO_CLIENT_SCENERY_ARCH_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// A pointed arch of cut stones, facing z, on steps at y = 0. In meters.
struct Arch {
  /// Half the way through, and the height that the sides are straight to.
  float half = 1.75f;
  float straight = 3.1f;
  /// The radius of each side's curve, over half.
  float curve = 2.9f;
  float thick = 0.8f;
  float deep = 1.1f;

  /// The top of the way through.
  float top() const;
};

/// How high the way through starts, on top of the steps.
inline constexpr float kArchSteps = 0.45f;

/// With gaps between them.
std::vector<Face> ArchStones(const Arch& arch, Color color, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ARCH_H_
