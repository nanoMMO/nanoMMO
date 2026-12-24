#ifndef NANOMMO_CLIENT_SCENERY_GATE_H_
#define NANOMMO_CLIENT_SCENERY_GATE_H_

#include <vector>

#include "client/render/cube.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The platform of each gate, with four pillars for one outside a crossing.
std::vector<Cube> GateCubes(const Terrain& terrain, int land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GATE_H_
