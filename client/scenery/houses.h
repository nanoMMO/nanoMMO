#ifndef NANOMMO_CLIENT_SCENERY_HOUSES_H_
#define NANOMMO_CLIENT_SCENERY_HOUSES_H_

#include <vector>

#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"

namespace nanommo {

/// A house whose walls stand on its footprint and lean over it as they rise.
/// The snow is from 0 to 1.
BuiltParts BuildHouse(const Placed& placed, float snow);

/// The clocks are the middles of its faces, with the way each one looks.
struct ClockFace {
  Vector3 at{};
  Vector3 out{};
  float radius = 1.0f;
};
BuiltParts BuildClockTower(const Placed& placed, float snow,
                           std::vector<ClockFace>& clocks);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_HOUSES_H_
