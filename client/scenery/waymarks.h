#ifndef NANOMMO_CLIENT_SCENERY_WAYMARKS_H_
#define NANOMMO_CLIENT_SCENERY_WAYMARKS_H_

#include <vector>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A staff in a pile of the land's stones, with a strip of cloth around it.
std::vector<Face> BuildWaymark(const Terrain& terrain,
                               const world::Stones& stones,
                               const world::Waymark& waymark);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WAYMARKS_H_
