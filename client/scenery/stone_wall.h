#ifndef NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
#define NANOMMO_CLIENT_SCENERY_STONE_WALL_H_

#include <vector>

#include "client/scenery/palisade.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The wall round the land's town, if it has one of stone, in courses of
/// blocks, each course half a block on from the one under it, that follow the
/// ground as it rises and falls along the bank, over a core of mortar, with
/// merlons along the outer side of its top and a pier at each side of a way in,
/// as the town's entry in the world file says. Where a building stands on the
/// wall's line, such as a gatehouse, the wall stops at it.
std::vector<Piece> StoneWall(const Terrain& terrain, const world::Town& town);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
