#ifndef NANOMMO_CLIENT_SCENERY_HOUSES_H_
#define NANOMMO_CLIENT_SCENERY_HOUSES_H_

#include <vector>

#include "client/render/camera.h"
#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"

namespace nanommo {

/// A house whose walls stand on its footprint and lean over it as they rise.
/// The snow is from 0 to 1.
BuiltParts BuildHouse(const Placed& placed, float snow);

/// Its floors and its roof as they lean and jut out, for a camera to stay out
/// of. Chimneys and dormers are left out, since they'd make it jump.
std::vector<Bulk> BulksOfHouse(const Placed& placed);
std::vector<Bulk> BulksOfClockTower(const Placed& placed);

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
