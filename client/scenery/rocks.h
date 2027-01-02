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

/// Rock of the dykes, on the sides and on top.
inline constexpr Color kBasalt{42, 38, 46, 255};
inline constexpr Color kBasaltTop{76, 69, 78, 255};

/// The same for the same seed, with the foot under y = 0. Bare stone with the
/// share of moss in the alpha, for BoulderAt() in crag.glsl. BlendRock() has
/// the colors of the top and the foot.
std::vector<Face> GrowRock(uint32_t seed, float metres, const Stones& stones);

/// A face of a rock with the moss mixed in, for a mesh without that shader.
Color FromAfar(const Face& face, const Stones& stones);

/// As low as the ground round the foot, which keeps it from floating. On a
/// cliff it leans with the face, with the foot in it.
Matrix RockTransform(const Rock& rock, const Terrain& terrain);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROCKS_H_
