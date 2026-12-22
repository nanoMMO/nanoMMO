#ifndef NANOMMO_COMMON_CONTENT_PLANTS_H_
#define NANOMMO_COMMON_CONTENT_PLANTS_H_

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// The biomes' plants, floors and flyers, and the lands' roads.
absl::Status CheckPlants(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_PLANTS_H_
