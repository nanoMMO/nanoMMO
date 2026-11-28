#ifndef NANOMMO_CLIENT_TOWERS_H_
#define NANOMMO_CLIENT_TOWERS_H_

#include <raylib.h>

#include <vector>

#include "client/animator.h"
#include "client/cube.h"

namespace nanommo {

/// A tower by a base in Campus Martius, of stones, as a gate's are, where its
/// figure stands: a wide base and a cap of the land's rock, and between them
/// a shaft in its faction's colours, with a pointed stone on top. Once it's
/// fallen, a stump of its shaft on its base, and its cap's stones beside it.
std::vector<Cube> TowerCubes(const Figure& figure, Color rock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_TOWERS_H_
