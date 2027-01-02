#ifndef NANOMMO_CLIENT_SCENERY_FOOTBRIDGE_H_
#define NANOMMO_CLIENT_SCENERY_FOOTBRIDGE_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "client/scenery/creepers.h"
#include "client/scenery/roads.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Mesh of a bridge over the deck, the rails and the piles in common/terrain.
///
/// ```
///   lantern post                 handrail, bowed between the posts
///        |     ___-----___       brace in some of the bays
///   =====|__---  |     |  ---__  planks across two beams
///   stones      pile  pile       cross braces between the piles of a pair
/// ```
struct Footbridge {
  Vector3 at{};
  BuiltParts parts;
  std::vector<Leaf> leaves;
};

/// One for each of the land's bridges.
std::vector<Footbridge> BuildFootbridges(const Terrain& terrain,
                                         const world::Land& own);

/// One at each end of a bridge with lanterns, on opposite sides.
std::vector<Lantern> BridgeLanterns(const Terrain& terrain,
                                    const world::Land& own);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FOOTBRIDGE_H_
