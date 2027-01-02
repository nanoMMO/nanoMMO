#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_FORTS_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_FORTS_H_

#include <vector>

#include "client/scenery/buildings.h"
#include "client/scenery/castle/model.h"
#include "common/content/castle.pb.h"
#include "common/content/world.pb.h"
#include "common/terrain/fort.h"
#include "common/terrain/place.h"

namespace nanommo {

/// The stone of a court, darkened by the rock of the canyons, with its trim and
/// its mortar, and its cloth.
castle::Look LookOf(const world::Canyons& canyons,
                    const world::Canyons::Court& court);

/// The bases of the factions in the canyons, where they are in the world. The
/// solids of PlanOf() in common/terrain/fort.h stop the players at them.
///
/// ```
///        _   _                 _   _
///       |_|_|_|   _   _   _   |_|_|_|      merlons
///       |     |__| |_| |_| |__|     |
///   /\  | [ ] |   .-------.   | [ ] |  /\  flags on the gate towers
///  /  \ |     |  /         \  |     | /  \
///  |  |=|     |=|           |=|     |=|  | round towers in the far corners
///  |__|_|_____|_|___________|_|_____|_|__|
/// ```
CastleModel FortsOf(const world::Canyons& canyons);

/// Meters from the walls and towers of a fort, seen from above. Negative inside
/// them and in the yard.
float FromMasonry(const Fort& fort, Place at);

/// Their flags, on the gate towers and along the walls.
std::vector<Mover> FortFlags(const world::Canyons& canyons);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_FORTS_H_
