#ifndef NANOMMO_CLIENT_SCENERY_GATE_H_
#define NANOMMO_CLIENT_SCENERY_GATE_H_

#include <vector>

#include "client/render/cube.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The stones round each gate, and its platform.
std::vector<Cube> GateCubes(const Terrain& terrain, int land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GATE_H_
