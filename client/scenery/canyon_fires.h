#ifndef NANOMMO_CLIENT_SCENERY_CANYON_FIRES_H_
#define NANOMMO_CLIENT_SCENERY_CANYON_FIRES_H_

#include <span>
#include <vector>

#include "client/scenery/canyons.h"
#include "client/scenery/crossing.h"
#include "client/scenery/shapes.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where the bowls of fire hang, at the rim of the bowl, with the front toward
/// the way. Ways next to each other share the bowls between them.
std::vector<Frame> FiresOf(const Terrain& terrain,
                           const world::Canyons& canyons);

/// The bowls on their brackets.
///
/// ```
///    |      )
///    |    \___/   Fires.height over the floor
///    |_____/
///    |
///    rock   |---| kFromWall
/// ```
std::vector<CanyonPiece> FireBowls(std::span<const Frame> fires);

std::vector<TaperFlame> FireFlames(std::span<const Frame> fires,
                                   const world::Canyons::Fires& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CANYON_FIRES_H_
