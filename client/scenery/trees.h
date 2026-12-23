#ifndef NANOMMO_CLIENT_SCENERY_TREES_H_
#define NANOMMO_CLIENT_SCENERY_TREES_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/bark.h"
#include "client/scenery/roots.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct GrownTree {
  /// A meter tall or taller, on y = 0 with its roots half under it.
  std::vector<Face> faces;
  Butt butt;
};

/// The same for the same seed.
GrownTree GrowTree(uint32_t seed, float metres = kTreeHeight,
                   const world::Broadleaf& kind = {});

uint32_t TreeSeed(const Tree& tree);

/// The yaw is in radians, and `metres` is the height the model was grown for.
Matrix TreeTransformAt(Vector3 foot, float yaw, float metres);

/// Where it stands on the land, with its roots along the ground.
Butt AddWildTree(std::vector<Face>& faces, const world::Wild& wild,
                 const Tree& tree, const Terrain& terrain);

void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TREES_H_
