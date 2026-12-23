#ifndef NANOMMO_CLIENT_SCENERY_ROCKS_H_
#define NANOMMO_CLIENT_SCENERY_ROCKS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.pb.h"
#include "common/terrain/rock_shape.h"
#include "common/terrain/terrain.h"

namespace nanommo {

Stones StonesOf(const world::Stones& stones);

/// The same for the same seed, with its foot under y = 0.
std::vector<Face> GrowRock(uint32_t seed, float metres, const Stones& stones);

/// As low as the ground round its foot, which keeps it from floating. On a
/// cliff it leans with the face, with its foot in it.
Matrix RockTransform(const Rock& rock, const Terrain& terrain);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROCKS_H_
