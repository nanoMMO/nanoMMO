#include "server/world/walking.h"

#include <algorithm>
#include <cmath>

namespace nanommo {

namespace {

constexpr float kBody = 0.4f;

// How many halvings find how far a step goes before what's in its way, which
// takes a run's step of 0.35 m to within 1.4 mm.
constexpr int kHalvings = 8;

}  // namespace

bool Blocks(const Built& built, float x, float z) {
  for (const Wall& wall : built.walls) {
    const float dx = wall.to.x - wall.from.x;
    const float dz = wall.to.z - wall.from.z;
    const float length = dx * dx + dz * dz;
    const float along =
        length > 0.0f
            ? ((x - wall.from.x) * dx + (z - wall.from.z) * dz) / length
            : 0.0f;
    const float at = std::clamp(along, 0.0f, 1.0f);
    if (std::hypot(x - wall.from.x - at * dx, z - wall.from.z - at * dz) <
        wall.thickness / 2.0f + kBody) {
      return true;
    }
  }
  for (const Column& column : built.columns) {
    if (std::hypot(x - column.at.x, z - column.at.z) < column.radius + kBody) {
      return true;
    }
  }
  return false;
}

Coordinate InsideEdge(const Terrain& terrain, Coordinate coordinate) {
  return std::clamp(coordinate, Coordinate(-terrain.edge()),
                    Coordinate(terrain.edge()));
}

void Walk(const Terrain& terrain, Coordinate& x, Coordinate& z, Coordinate to_x,
          Coordinate to_z, const Built* built) {
  const auto open = [&terrain, built](Coordinate at_x, Coordinate at_z) {
    return terrain.Walkable(at_x.metres(), at_z.metres()) &&
           (built == nullptr || !Blocks(*built, at_x.metres(), at_z.metres()));
  };
  // As far toward the place as it's open, from where it is, which is up to
  // what's in the way, whatever the length of the step. A step that stopped
  // short of it would leave the server and the client's prediction, whose
  // steps between ticks are shorter, apart by up to a step, and the player
  // drawn shaking against it.
  const auto reach = [&open](Coordinate& at_x, Coordinate& at_z,
                             Coordinate want_x, Coordinate want_z) {
    const float dx = want_x - at_x;
    const float dz = want_z - at_z;
    float open_part = 0.0f;
    float shut_part = 1.0f;
    for (int halving = 0; halving < kHalvings; ++halving) {
      const float middle = (open_part + shut_part) / 2.0f;
      if (open(at_x + dx * middle, at_z + dz * middle)) {
        open_part = middle;
      } else {
        shut_part = middle;
      }
    }
    at_x = at_x + dx * open_part;
    at_z = at_z + dz * open_part;
  };
  if (open(to_x, to_z)) {
    x = to_x;
    z = to_z;
  } else if (open(to_x, z)) {
    // Along x, sliding along what's in the way, and up to it along z.
    x = to_x;
    reach(x, z, x, to_z);
  } else if (open(x, to_z)) {
    z = to_z;
    reach(x, z, to_x, z);
  } else {
    reach(x, z, to_x, to_z);
  }
}

void WalkAlong(const Terrain& terrain, Coordinate& x, Coordinate& z,
               float direction_x, float direction_z, bool run, float seconds,
               const Built* built, const Pace& pace) {
  // A diagonal goes no faster than a straight line. The server's input is
  // that long at most already, but the client walks you with the keys as they
  // are, and W and D together would take it ahead of the server.
  const float length = std::hypot(direction_x, direction_z);
  if (length > 1.0f) {
    direction_x /= length;
    direction_z /= length;
  }
  const float speed = run ? pace.run : pace.walk;
  Walk(terrain, x, z, InsideEdge(terrain, x + direction_x * speed * seconds),
       InsideEdge(terrain, z + direction_z * speed * seconds), built);
}

void Prowl(const Terrain& terrain, Coordinate& x, Coordinate& z,
           Coordinate to_x, Coordinate to_z) {
  if (terrain.InTown(to_x.metres(), to_z.metres()) &&
      !terrain.InTown(x.metres(), z.metres())) {
    return;
  }
  Walk(terrain, x, z, to_x, to_z);
}

}  // namespace nanommo
