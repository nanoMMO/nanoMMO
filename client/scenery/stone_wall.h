#ifndef NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
#define NANOMMO_CLIENT_SCENERY_STONE_WALL_H_

#include <vector>

#include "client/scenery/palisade.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Stops at a building on its line, such as a gatehouse.
std::vector<Piece> StoneWall(const Terrain& terrain, const world::Town& town);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STONE_WALL_H_
