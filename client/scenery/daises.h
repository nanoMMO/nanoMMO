#ifndef NANOMMO_CLIENT_SCENERY_DAISES_H_
#define NANOMMO_CLIENT_SCENERY_DAISES_H_

#include <vector>

#include "client/scenery/canyons.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// The platforms of the courts in volcanic glass, with their stairs, corner
/// pillars and posts for fires. Tops and steps follow the floors of
/// PlanOf(Dais).
///
/// ```
///      /\                    /\     broken point
///     |  |                  |  |
///     |  |                  |  |    shaft with eight sides
///    _|__|_                _|__|_
///   |______|______________|______|  plinths and slabs
///  _|                            |_ steps, across the slope of the floor
/// ```
std::vector<CanyonPiece> Daises(const world::Canyons& canyons);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_DAISES_H_
