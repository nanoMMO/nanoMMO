#ifndef NANOMMO_SERVER_WORLD_WALKING_H_
#define NANOMMO_SERVER_WORLD_WALKING_H_

#include <vector>

#include "common/terrain/terrain.h"

namespace nanommo {

/// In tiles a second. A tile is a metre, and walking is the walk clip's speed.
inline constexpr float kWalkSpeed = 1.8f;
inline constexpr float kRunSpeed = 3.1f;

struct Wall {
  Place from;
  Place to;
  float thickness = 0.0f;
};

struct Column {
  Place at;
  float radius = 0.0f;
};

struct Built {
  std::vector<Wall> walls;
  std::vector<Column> columns;
};

bool Blocks(const Built& built, float x, float z);

/// Moves to the place, or if the terrain's in the way there, as far as it can
/// along x or along z alone, so that it slides along a coast.
void Walk(const Terrain& terrain, float& x, float& z, float to_x, float to_z,
          const Built* built = nullptr);

/// Walks a monster as Walk does, short of a town, which it doesn't step into,
/// though one that's inside may walk out.
void Prowl(const Terrain& terrain, float& x, float& z, float to_x, float to_z);

/// Walks from x, z for that many seconds along the direction at walk or run
/// speed, no faster diagonally, on land inside the edge. The server and the
/// client's prediction both walk with it, which needs them to agree.
void WalkAlong(const Terrain& terrain, float& x, float& z, float direction_x,
               float direction_z, bool run, float seconds,
               const Built* built = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WALKING_H_
