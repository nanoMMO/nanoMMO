#ifndef NANOMMO_SERVER_WORLD_DASH_H_
#define NANOMMO_SERVER_WORLD_DASH_H_

#include <cstdint>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

struct Air;

/// A dash adds a way to the walk of the same time. The speed of the way falls
/// linearly to 0, where the walk takes over.
///
/// ```
///   m/s
///    46 |.
///       |   ' .
///       |        ' .
///     3 |-----------------'.------------ walk
///       +-------------------+----------> s
///       press             lasts
/// ```
struct Dash {
  /// Seconds left of the dash, and until the next one can start.
  float left = 0.0f;
  float cooldown = 0.0f;
  /// Radians, 0 faces +z.
  float yaw = 0.0f;
  /// Keys::dashes of the last input.
  uint32_t presses = 0;
  /// Dashes so far.
  uint32_t count = 0;

  friend bool operator==(const Dash&, const Dash&) = default;
};

bool CanDash(const Terrain& terrain, Position at, const Dash& dash,
             const Pace& pace);

/// Compares Keys::dashes with the last input's. Starts a dash if `may`.
void StartDash(const Terrain& terrain, Position at, Dash& dash,
               uint32_t presses, float yaw, bool may, const Pace& pace);

/// Moves by the dash alone, along obstacles as a walk does. In the air it keeps
/// the level. Ends in deep water.
void DashAlong(const Terrain& terrain, Position& at, Air& air, float seconds,
               const Built* built, const Pace& pace);

/// Once per tick, before Move().
void CoolDown(Dash& dash, float seconds);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_DASH_H_
