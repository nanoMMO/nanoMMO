#ifndef NANOMMO_CLIENT_SCENERY_TOWERS_H_
#define NANOMMO_CLIENT_SCENERY_TOWERS_H_

#include <raylib.h>

#include <vector>

#include "client/figures/animator.h"
#include "client/render/cube.h"

namespace nanommo {

/// A Campus Martius tower by a base, of stones like a gate's, its base and cap
/// of the land's rock, its shaft in its faction's colours and a pointed stone
/// on top. Once fallen, a stump with the cap's stones beside it.
std::vector<Cube> TowerCubes(const Figure& figure, Color rock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TOWERS_H_
