#ifndef NANOMMO_CLIENT_SCENERY_TOWERS_H_
#define NANOMMO_CLIENT_SCENERY_TOWERS_H_

#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/cube.h"

namespace nanommo {

/// A Campus Martius tower in its faction's colors, or its stump once fallen.
std::vector<Cube> TowerCubes(const Figure& figure, Color rock,
                             float cut = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TOWERS_H_
