#ifndef NANOMMO_CLIENT_FIGURES_FLITS_H_
#define NANOMMO_CLIENT_FIGURES_FLITS_H_

#include <cstdint>
#include <optional>
#include <vector>

#include <raylib.h>

#include "common/content/skills.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Place that a figure is drawn at while a skill with spots plays.
struct Flit {
  /// The feet of the body before the pitch, which turns it about the waist.
  Vector3 at;
  float yaw = 0.0f;
  /// Radians, face down.
  float pitch = 0.0f;
  /// Index into Look.spots from 1.
  int spot = 0;
};

/// Seconds from one spot to the next, two frames at 60 a second.
inline constexpr float kArrives = 0.035f;

/// Body that a skill with spots strikes at, as drawn. Meters.
struct Stature {
  Vector3 at;
  float yaw = 0.0f;
  float half_wide = 0.3f;
  float half_long = 0.3f;
  float height = 1.8f;
};

/// Spot of a cast, fitted to the target.
struct Perch {
  /// Arrival in seconds from the start of the cast.
  float at = 0.0f;
  bool home = false;
  /// A monster's id, or 0.
  uint32_t target = 0;
  Flit place;
  Stature mark;
};

/// Fits a spot to the body. A spot behind a wall or in deep water moves to the
/// other side of the target, else to the player's side.
///
/// ```
///   mark     half   height     up 0.6, off 1.0
///   rat      0.1 m   0.6 m     1.1 m out,  0.7 m high, face down
///   mammoth  1.9 m   3.3 m     2.9 m out,  2.3 m high, level
/// ```
Flit FitSpot(const skills::Spot& spot, const Stature& mark, Vector3 home,
             const Terrain* terrain);

/// t is in [0, 1].
Flit Between(const Flit& from, const Flit& to, float t);

/// Where a figure is at `time` in seconds, nullopt before the first spot and
/// once back home.
std::optional<Flit> FlitAt(const std::vector<Perch>& perches, const Flit& home,
                           float time);

/// The turn about the waist and the move to the place.
Matrix Turned(const Flit& flit);

/// About where the arms turn round.
Vector3 ShouldersAt(const Flit& flit);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FLITS_H_
