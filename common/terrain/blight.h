#ifndef NANOMMO_COMMON_TERRAIN_BLIGHT_H_
#define NANOMMO_COMMON_TERRAIN_BLIGHT_H_

#include <cstdint>

namespace nanommo {

/// Patch of corrupted ground. Meters.
struct Blighted {
  /// Also the seed of the outline.
  uint32_t id = 0;
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  /// [0, 1]. Spreads from the middle to the border.
  float grown = 0.0f;
  /// With loose cubes over it.
  bool fog = false;
};

/// 1 in the middle and 0 along the uneven border, which stays within the
/// radius.
float StrengthAt(const Blighted& patch, float x, float z);

/// The growth at which a point of a strength is covered.
float CoveredFrom(float strength);

/// Whether a point is covered at the patch's growth.
bool Covers(const Blighted& patch, float x, float z);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_BLIGHT_H_
