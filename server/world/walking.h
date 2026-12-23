#ifndef NANOMMO_SERVER_WORLD_WALKING_H_
#define NANOMMO_SERVER_WORLD_WALKING_H_

#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// m/s. The walking speed matches the walk animation.
inline constexpr float kWalkSpeed = 1.8f;
inline constexpr float kRunSpeed = 3.1f;

struct Pace {
  float walk = kWalkSpeed;
  float run = kRunSpeed;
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

Coordinate InsideEdge(const Terrain& terrain, Coordinate coordinate);

/// Moves with collision, sliding along obstacles. Updates the storey.
void Walk(const Terrain& terrain, Position& at, Coordinate to_x,
          Coordinate to_z, const Built* built = nullptr);

/// Walk for monsters, which can leave a town or a crossing but not enter one.
void Prowl(const Terrain& terrain, Position& at, Coordinate to_x,
           Coordinate to_z);

/// Shared with the client's prediction, which has to agree to the millimeter.
void WalkAlong(const Terrain& terrain, Position& at, float direction_x,
               float direction_z, bool run, float seconds,
               const Built* built = nullptr, const Pace& pace = {});

/// Distance from a site of the land's storeys within which RoundOff() rounds.
/// A horse takes over half a second, longer than the client waits for a
/// correction. Meters.
constexpr float kRounded = 4.0f;

/// Rounds to centimeters near a site, as in snapshots. Prediction then starts
/// from the server's exact position.
void RoundOff(const Terrain& terrain, Position& at,
              const Built* built = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WALKING_H_
