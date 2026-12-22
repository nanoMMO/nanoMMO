#ifndef NANOMMO_SERVER_WORLD_WALKING_H_
#define NANOMMO_SERVER_WORLD_WALKING_H_

#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In meters a second. Walking is the speed of the walk clip.
inline constexpr float kWalkSpeed = 1.8f;
inline constexpr float kRunSpeed = 3.1f;

struct Pace {
  float walk = kWalkSpeed;
  float run = kRunSpeed;
};

/// A straight wall from one place to another, this many meters thick.
struct Wall {
  Place from;
  Place to;
  float thickness = 0.0f;
};

/// A round column, with its radius in meters.
struct Column {
  Place at;
  float radius = 0.0f;
};

/// Such as a lobby's walls and columns.
struct Built {
  std::vector<Wall> walls;
  std::vector<Column> columns;
};

/// For a body with a radius of 0.4 m.
bool Blocks(const Built& built, float x, float z);

Coordinate InsideEdge(const Terrain& terrain, Coordinate coordinate);

/// Slides along what's in the way, and stops within a few millimeters of it. In
/// a castle, `at` ends on the storey whose floor the steps lead to.
void Walk(const Terrain& terrain, Position& at, Coordinate to_x,
          Coordinate to_z, const Built* built = nullptr);

/// As Walk, but a monster doesn't step into a town. One inside may walk out.
void Prowl(const Terrain& terrain, Position& at, Coordinate to_x,
           Coordinate to_z);

/// To the nearest millimeter, as the server and the client's prediction have to
/// agree. Diagonals aren't faster.
void WalkAlong(const Terrain& terrain, Position& at, float direction_x,
               float direction_z, bool run, float seconds,
               const Built* built = nullptr, const Pace& pace = {});

/// In a land with storeys, to a whole centimeter, as places are sent. The
/// client then predicts from the very place the server has, where one a few
/// millimeters off could pass a doorpost that stops the other.
void RoundOff(const Terrain& terrain, Position& at,
              const Built* built = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WALKING_H_
