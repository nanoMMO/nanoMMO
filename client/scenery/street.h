#ifndef NANOMMO_CLIENT_SCENERY_STREET_H_
#define NANOMMO_CLIENT_SCENERY_STREET_H_

#include <vector>

#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"
#include "client/scenery/paving.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

BuiltParts BuildLamp(const Placed& placed, float snow);

BuiltParts BuildProp(const Placed& placed, float snow);

/// Each hangs from its two ends and sways in the wind.
std::vector<Raised> HangGarlands(const Terrain& terrain,
                                 const world::Town& town);

/// Heaps of snow along the walls that the sun doesn't reach.
std::vector<Raised> DriftSnow(const Terrain& terrain,
                              const std::vector<Placed>& placed,
                              const Paved& paved, float snow);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STREET_H_
