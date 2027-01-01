#ifndef NANOMMO_COMMON_CONTENT_BIOME_CHECKS_H_
#define NANOMMO_COMMON_CONTENT_BIOME_CHECKS_H_

#include "absl/status/status.h"

#include "common/content/world.pb.h"

namespace nanommo {

/// The colors, skies, weather, chord and turf of a biome.
absl::Status CheckBiome(const world::Biome& biome);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_BIOME_CHECKS_H_
