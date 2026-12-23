#ifndef NANOMMO_COMMON_CONTENT_SKY_ISLANDS_H_
#define NANOMMO_COMMON_CONTENT_SKY_ISLANDS_H_

#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The floating islands of a land, for its terrain.
std::vector<SkyIsland> SkyIslandsOf(const world::Land& land);

absl::Status CheckSkyIslands(const world::Land& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKY_ISLANDS_H_
