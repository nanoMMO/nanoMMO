#ifndef NANOMMO_CLIENT_SCENERY_POOLS_H_
#define NANOMMO_CLIENT_SCENERY_POOLS_H_

#include <vector>

#include <raylib.h>

namespace nanommo {

/// Water that runs over the lip of a bowl all round. Meters.
struct Spill {
  /// Center of the lip.
  Vector3 at{};
  float radius = 1.0f;
  /// Down to the water below.
  float drop = 1.0f;
};

/// Round surface of still water that ripples outward. Meters.
struct Pool {
  Vector3 at{};
  float radius = 1.0f;
  /// Distance from the middle at which water lands in it.
  float lands = 0.0f;
};

struct FountainWater {
  std::vector<Spill> spills;
  std::vector<Pool> pools;
};

/// Speed over the lip, m/s.
inline constexpr float kSpillSpeed = 0.45f;

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_POOLS_H_
