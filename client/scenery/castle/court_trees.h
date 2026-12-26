#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_COURT_TREES_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_COURT_TREES_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The stone ring round a tree in a courtyard, in meters. Its outer radius is
/// half the fitting's width.
struct TreeRing {
  static constexpr float kThickness = 0.3f;
  /// Height of the soil inside over the court.
  static constexpr float kSoil = 0.42f;
};

/// Height of a court tree's lowest leaves over the soil, in meters.
inline constexpr float kCourtClear = 4.0f;

/// The trees of a castle's plan, of the first broad-leaved species that grows
/// wild on the land, in the land's tint. Empty for a land without a castle.
/// `own` is from LandOf(), with its (0, 0) at `middle` in the world.
std::vector<Raised> CourtTrees(const world::Land& own, Place middle,
                               Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_COURT_TREES_H_
