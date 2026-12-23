#ifndef NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
#define NANOMMO_CLIENT_SCENERY_STONE_WALL_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/creepers.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Soil;

/// A few meters of a wall, for one chunk.
struct WallPiece {
  /// On the center line.
  Vector3 at{};
  std::vector<Face> stones;
  std::vector<Leaf> leaves;
};

/// The wall between a town's gates, with the plants on it.
///
/// ```
///   WallShape  course edges, faces, fallen courses
///      |
///      +--> core of mortar, blocks, boulders at the foot, top slabs, merlons
///      +--> buttresses, spouts, piers at the gates
///      +--> stems (creepers.h) and tufts in the joints
/// ```
std::vector<WallPiece> StoneWall(const Terrain& terrain,
                                 const world::Town& town);

/// Blends the stones from triangle `first` into the ground, with moss above
/// it.
void BlendWall(Triangles& triangles, int first, const world::StoneWall& wall,
               const Soil& soil);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
