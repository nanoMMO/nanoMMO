#ifndef NANOMMO_CLIENT_SCENERY_LEAFAGE_H_
#define NANOMMO_CLIENT_SCENERY_LEAFAGE_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// A part of a tree's crown that Foliage grows leaves on. It's an ellipsoid, or
/// a tier of a fir, which is a cone with a jagged rim.
struct LeafClump {
  /// Of a tier, the tip of the cone.
  Vector3 middle{};
  /// Half axes along x, up and along z, before the turn. A tier has the radius
  /// in x.
  Vector3 reach{};
  /// Half axis down from the middle. Of a tier, down to the ends of the boughs.
  float belly = 0.0f;
  /// About y, in radians.
  float turn = 0.0f;
  /// Of a tier, and 0 for an ellipsoid.
  int boughs = 0;
  Color color = WHITE;
};

/// The leaves of a tree where it stands.
struct Leafage {
  std::vector<LeafClump> clumps;
  /// Length of a leaf in meters.
  float leaf = 0.0f;
  /// What the crown is lit as, in the mean of the leaf colors.
  Triangles::Ball crown;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LEAFAGE_H_
