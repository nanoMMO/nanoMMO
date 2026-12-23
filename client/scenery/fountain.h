#ifndef NANOMMO_CLIENT_SCENERY_FOUNTAIN_H_
#define NANOMMO_CLIENT_SCENERY_FOUNTAIN_H_

#include <vector>

#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"
#include "client/scenery/pools.h"

namespace nanommo {

BuiltParts BuildFountain(const Placed& placed, float snow);

/// Of all fountains, for Falls to draw.
FountainWater WaterOf(const std::vector<Placed>& placed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FOUNTAIN_H_
