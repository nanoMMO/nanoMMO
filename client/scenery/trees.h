#ifndef NANOMMO_CLIENT_SCENERY_TREES_H_
#define NANOMMO_CLIENT_SCENERY_TREES_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/bark.h"
#include "client/scenery/leafage.h"
#include "client/scenery/roots.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct GrownTree {
  /// A meter tall or taller, on y = 0 with the roots half under it.
  std::vector<Face> faces;
  Butt butt;
  /// In the units of the faces.
  std::vector<LeafClump> clumps;
  /// Length of a leaf or a spray of needles in meters.
  float leaf = 0.0f;
};

/// Height of a wild tree's lowest leaves over the foot, in meters, which keeps
/// them out of the view from behind a player.
inline constexpr float kWildClear = 10.0f;

/// The same for the same seed. The trunk is lengthened for the leaves to start
/// `clear` meters up.
GrownTree GrowTree(uint32_t seed, float metres = kTreeHeight,
                   const world::Broadleaf& kind = {}, float clear = kWildClear);

/// The yaw is in radians, and `metres` is the height the model was grown for.
Matrix TreeTransformAt(Vector3 foot, float yaw, float metres);

/// Moves faces and clumps from the units they grew in to the tree's place.
void Plant(GrownTree& tree, Vector3 foot, float yaw, float metres);

/// Where it stands on the land, with the roots along the ground.
GrownTree GrowWildTree(const world::Wild& wild, const Tree& tree,
                       const Terrain& terrain);

/// The ball that the leaves of a tree are lit as, in the mean of their colors.
Triangles::Ball CrownOf(const std::vector<Face>& faces, const Matrix& transform,
                        Color tint);

/// What Foliage grows on a tree that is in place.
Leafage LeafageOf(const GrownTree& tree, Color tint);

void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TREES_H_
