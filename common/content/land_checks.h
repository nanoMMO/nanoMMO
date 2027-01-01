#ifndef NANOMMO_COMMON_CONTENT_LAND_CHECKS_H_
#define NANOMMO_COMMON_CONTENT_LAND_CHECKS_H_

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// The biomes, and the names, kinds and gates of the lands.
absl::Status CheckLands(const world::World& world);

/// Whether a terrain can be made of the land, as LandOf() gives it.
absl::Status CheckLand(const world::Land& land);

/// Requires CheckLands().
absl::Status CheckPastures(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_LAND_CHECKS_H_
