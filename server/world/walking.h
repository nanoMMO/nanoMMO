#ifndef NANOMMO_SERVER_WORLD_WALKING_H_
#define NANOMMO_SERVER_WORLD_WALKING_H_

#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In tiles a second. A tile is a metre, and walking is the walk clip's speed.
inline constexpr float kWalkSpeed = 1.8f;
inline constexpr float kRunSpeed = 3.1f;

struct Pace {
  float walk = kWalkSpeed;
  float run = kRunSpeed;
};

/// A straight wall from one place to another, this many metres thick.
struct Wall {
  Place from;
  Place to;
  float thickness = 0.0f;
};

/// A round column, with its radius in metres.
struct Column {
  Place at;
  float radius = 0.0f;
};

/// What's built on a land that players can't walk through, such as a lobby's
/// walls and columns.
struct Built {
  std::vector<Wall> walls;
  std::vector<Column> columns;
};

/// Whether a body with a radius of 0.4 m at the place would stand in a wall or
/// a column.
bool Blocks(const Built& built, float x, float z);

/// The coordinate held within the land's edge, which everything walks inside.
Coordinate InsideEdge(const Terrain& terrain, Coordinate coordinate);

/// Moves to the place, or if the terrain or what's built is in the way there,
/// as far as it can along x or along z alone, so that it slides along a coast
/// or a wall, and up to what's in the way on the other, or else up to it
/// toward the place, within a few millimetres.
void Walk(const Terrain& terrain, Coordinate& x, Coordinate& z, Coordinate to_x,
          Coordinate to_z, const Built* built = nullptr);

/// Walks a monster as Walk does, short of a town, which it doesn't step into,
/// though one that's inside may walk out.
void Prowl(const Terrain& terrain, Coordinate& x, Coordinate& z,
           Coordinate to_x, Coordinate to_z);

/// Walks from x, z for that many seconds along the direction at walk or run
/// speed, no faster diagonally, on land inside the edge and round what's
/// built, to the nearest millimetre. The server and the client's prediction
/// both walk with it, which needs them to agree.
void WalkAlong(const Terrain& terrain, Coordinate& x, Coordinate& z,
               float direction_x, float direction_z, bool run, float seconds,
               const Built* built = nullptr, const Pace& pace = {});

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WALKING_H_
