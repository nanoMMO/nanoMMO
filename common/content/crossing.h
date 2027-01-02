#ifndef NANOMMO_COMMON_CONTENT_CROSSING_H_
#define NANOMMO_COMMON_CONTENT_CROSSING_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Height of the platform over the ground at the foot of the steps, and the
/// width of the steps. Meters.
inline constexpr float kCrossingRise = 0.5f;
inline constexpr float kCrossingSteps = 1.8f;

/// Meters from a gate's center to the center of the scenery behind it.
inline constexpr float kMarkOut = 6.4f;

/// Half the side of the square paved for a gate. Meters.
inline constexpr float kGateYard = 4.4f;

/// Axes of a gate at a crossing. `out` points away from the crossing's center,
/// and `across` to the right of someone looking that way.
struct GateAxes {
  float x = 0.0f;
  float z = 0.0f;
  /// Radians, clockwise from north.
  float yaw = 0.0f;

  Place At(float across, float out) const;
};

struct Taper {
  float x = 0.0f;
  float z = 0.0f;
  float height = 0.0f;
  /// Diameter at the foot.
  float wide = 0.0f;
  uint32_t seed = 0;
};

/// Whether the gate is on the platform.
bool AtCrossing(const world::Crossing& crossing, const world::Gate& gate);

GateAxes AxesOf(const world::Crossing& crossing, const world::Gate& gate);

/// Gate::facing, from the entry or toward the center of the crossing that the
/// gate is on.
std::optional<float> FacingOf(const world::Land& land, const world::Gate& gate);

/// Gate::pillars.
bool HasPillars(const world::Land& land, const world::Gate& gate);

/// Spread over the edge of the platform between the gates and the way in.
std::vector<Taper> TapersOf(const world::Land& land);

/// The knoll, then the platform on it.
std::vector<Pad> PadsOf(const world::Crossing& crossing);

Crossing GuardedBy(const world::Crossing& crossing);

/// Tapers, signposts, and the scenery behind the gates.
std::vector<Footprint> FootprintsOf(const world::Land& land);

absl::Status CheckCrossing(const world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CROSSING_H_
