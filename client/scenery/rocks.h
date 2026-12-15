#ifndef NANOMMO_CLIENT_SCENERY_ROCKS_H_
#define NANOMMO_CLIENT_SCENERY_ROCKS_H_

#include <raylib.h>

#include <cstdint>
#include <vector>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// How much of a rock's height is under the ground, so that it sits in the
/// earth instead of on it.
constexpr float kRockSunk = 0.15f;

/// The colours of a land's stones in its entry in the world file, which are
/// 0xRRGGBBAA there.
Stones StonesOf(const world::Stones& stones);

/// The rock the seed grows, the same each time, `metres` across at its widest
/// and longer one way than the other, a lumpy ball of facets, flattened, with
/// a few faces cut flat as broken stone is. Its foot is kRockSunk of its
/// height under y = 0. Its faces are in the land's stone colours, each a
/// little lighter or darker, with patches of what grows on its top and the
/// colour of its foot near the ground. A boulder gets four times the facets
/// of a small rock.
std::vector<Face> GrowRock(uint32_t seed, float metres, const Stones& stones);

/// Turns the rock and stands it on the ground, as low as the ground round its
/// foot, so that on a slope its downhill side doesn't float.
Matrix RockTransform(const Rock& rock, const Terrain& terrain);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROCKS_H_
