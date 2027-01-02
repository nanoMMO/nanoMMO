#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_GRAVES_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_GRAVES_H_

#include <cstdint>
#include <vector>

#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.h"

namespace nanommo {

/// A stone coffin on a plinth. The lid has a carved knight, or has slid off.
void AddTomb(Works& works, const Quarry& quarry, const CastleFitting& tomb,
             uint32_t seed);

/// A heap of skulls and long bones of that radius in meters.
void AddBones(Works& works, const Quarry& quarry, const FittingFrame& frame,
              float radius, uint32_t seed);

/// Shelves for the dead that a NICHES fitting cuts into a wall's face, three
/// over each other. Empty for a fitting on another face.
std::vector<Gap> NicheGaps(const WallFrame& frame, const CastleFitting& niches);

/// One shelf from the edge to the back, with what lies on it.
void AddNiche(Works& works, const Quarry& quarry, const WallFrame& frame,
              const Gap& gap, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_GRAVES_H_
