#ifndef NANOMMO_SERVER_WORLD_WALKING_H_
#define NANOMMO_SERVER_WORLD_WALKING_H_

#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// m/s, a whole number of millimeters a tick. The gaits in data/rig.txtpb have
/// the same, which keeps the feet planted.
inline constexpr float kWalkSpeed = 2.2f;
inline constexpr float kRunSpeed = 4.66f;

/// Speeds of a mount in the air in m/s. All 0 for one without wings.
struct Wings {
  float ahead = 0.0f;
  float climb = 0.0f;
  float sink = 0.0f;
};

struct Pace {
  float walk = kWalkSpeed;
  float run = kRunSpeed;
  /// Multiplies the height of a jump.
  float leap = 1.0f;
  Wings wings;
  /// Multiplies the distance of a dash. 0 on a mount.
  float dash = 1.0f;
};

/// thickness is in meters.
struct Wall {
  Place from;
  Place to;
  float thickness = 0.0f;
};

/// radius is in meters.
struct Column {
  Place at;
  float radius = 0.0f;
};

/// Obstacles placed by the game, such as the walls and columns of a lobby.
struct Built {
  std::vector<Wall> walls;
  std::vector<Column> columns;
};

/// For a body with a radius of 0.4 m.
bool Blocks(const Built& built, float x, float z);

/// The closest place that is inside the walkable area.
Position InsideEdge(const Terrain& terrain, Coordinate x, Coordinate z);

/// Moves with collision, sliding along obstacles. Updates the storey. Goes into
/// water up to `deepest`.
void Walk(const Terrain& terrain, Position& at, Coordinate to_x,
          Coordinate to_z, const Built* built = nullptr,
          float deepest = Terrain::kAnyDepth);

/// Walk for monsters, which can leave a town or a crossing but not enter one.
void Prowl(const Terrain& terrain, Position& at, Coordinate to_x,
           Coordinate to_z, float deepest);

/// m/s. Slower in water, by its depth.
float SpeedAt(const Terrain& terrain, Position at, bool run, const Pace& pace);

/// One tick of a player's input on foot or afloat, see Move() in air.h. Shared
/// with the client's prediction, which has to agree to the millimeter. Swimmers
/// drift with the current and rise or sink by `rise`, from -1 to 1.
///
/// ```
///   depth     0       wading           floats               bed
///   ground  ---+--------------------------+-------------------+
///   speed      | pace * Lerp(1, share)    | pace * share + current
///   height     | 0                        | += dive, rise or buoyancy,
///              |                          |    from the bed to 0
/// ```
void WalkAlong(const Terrain& terrain, Position& at, float direction_x,
               float direction_z, bool run, float seconds,
               const Built* built = nullptr, const Pace& pace = {},
               float rise = 0.0f);

/// Distance from a site of the land's storeys within which RoundOff() rounds.
/// A horse takes over half a second, longer than the client waits for a
/// correction. Meters.
constexpr float kRounded = 4.0f;

/// Rounds the height to centimeters, and near a site the rest too, as in
/// snapshots. Prediction then starts from the server's exact position.
void RoundOff(const Terrain& terrain, Position& at,
              const Built* built = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WALKING_H_
