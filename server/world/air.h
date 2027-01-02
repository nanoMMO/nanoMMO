#ifndef NANOMMO_SERVER_WORLD_AIR_H_
#define NANOMMO_SERVER_WORLD_AIR_H_

#include <cstdint>

#include "common/terrain/coordinate.h"
#include "common/terrain/ground.h"
#include "common/terrain/terrain.h"
#include "server/world/dash.h"
#include "server/world/walking.h"

namespace nanommo {

/// Movement input of one tick.
struct Keys {
  float x = 0.0f;
  float z = 0.0f;
  bool run = false;
  /// Walks with the back first, see Backs().
  bool back = false;
  /// Vertical input of a swimmer and a flyer, from -1 to 1.
  float rise = 0.0f;
  /// Presses of the jump key so far, which survives a skipped input.
  uint32_t jumps = 0;
  /// The key is held.
  bool jump = false;
  /// Presses of the dash key so far, and where the last one leads. Radians.
  uint32_t dashes = 0;
  float dash_yaw = 0.0f;
  /// False for one who can't take off, such as the dead.
  bool may_jump = true;
  bool may_dash = true;
};

/// What a body in the air has besides a Position. All zero on foot, apart
/// from `tired`, `presses` and `dash`.
struct Air {
  /// m/s, up. Below 0 in deep water during the dive after a long fall.
  float climb = 0.0f;
  /// m/s along x and z.
  float drift_x = 0.0f;
  float drift_z = 0.0f;
  /// Seconds left in which a press before the landing counts, and one after
  /// stepping off an edge.
  float early = 0.0f;
  float late = 0.0f;
  /// The key has been held since the take-off.
  bool held = false;
  /// Wings carry the body.
  bool wings = false;
  /// Share of Wings::lasts that is used up. At 1, wings go down to land.
  float tired = 0.0f;
  /// Keys::jumps of the last input.
  uint32_t presses = 0;
  Dash dash;

  friend bool operator==(const Air&, const Air&) = default;
};

/// Forces on a body in the air.
struct Flight {
  /// Horizontal velocity to steer to in m/s, and the acceleration toward it.
  float wish_x = 0.0f;
  float wish_z = 0.0f;
  float steering = 0.0f;
  /// Downward acceleration while it climbs and while it falls. Above 0.
  float rising = 0.0f;
  float falling = 0.0f;
  float fastest_fall = 0.0f;
  /// Value of Air::late on stepping off an edge.
  float late = 0.0f;
  /// For wings, which replace the fall. The vertical speed to go to in m/s, and
  /// the acceleration toward it.
  float wish_climb = 0.0f;
  float lifting = 0.0f;
  /// Goes down to the ground.
  bool lands = false;
};

/// In the air or on top of a solid, where Fly() moves the body.
inline bool Aloft(Position at, const Air& air) {
  return Terrain::Aloft(at) || air.climb != 0.0f;
}

/// Aloft() without a solid underfoot.
bool InTheAir(const WorldGround& ground, Position at, const Air& air);

/// Whether a step on foot ends past the edge of a floating island, with a fall
/// below. The way is in meters.
bool StepsOff(const WorldGround& ground, Position at, float along_x,
              float along_z);

/// Moves a body that's Aloft(). Returns the seconds left once it's back on
/// foot or afloat, else 0. The curve is exact, which lets the client draw a
/// part of a tick.
///
/// ```
///   per slice of 25 ms
///     RoomAt() --> across, with the soles at their level
///              --> up or down, from Room::under to Room::over
///                    |
///                    +-- on a top    walks, until past the edge
///                    +-- on the rest height 0, WalkAlong() takes over
/// ```
float Fly(const WorldGround& ground, Position& at, Air& air,
          const Flight& flight, float seconds, const Built* built = nullptr);

/// Tires open wings, and rests closed ones by the rules of the land. Runs
/// before Move(), on foot too. True in the tick that uses up the last of
/// Wings::lasts.
bool Tire(const WorldGround& ground, Position at, Air& air, const Wings& wings,
          float seconds);

/// Whether the keys move a body backwards, at Pace::back and without a run. Not
/// afloat, on a mount or in a dash.
bool Backs(const WorldGround& ground, Position at, const Air& air,
           const Keys& keys, const Pace& pace);

/// One tick of a player's input, on foot, afloat or in the air. Shared with the
/// client's prediction.
void Move(const WorldGround& ground, Position& at, Air& air, const Keys& keys,
          float seconds, const Built* built = nullptr, const Pace& pace = {});

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_AIR_H_
