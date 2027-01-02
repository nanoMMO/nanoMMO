#ifndef NANOMMO_CLIENT_SCENERY_TOWERS_H_
#define NANOMMO_CLIENT_SCENERY_TOWERS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/limbs.h"
#include "client/physics/physics.h"
#include "client/render/cube.h"
#include "common/content/skills.h"

namespace nanommo {

/// A stone that comes off a Campus Martius tower. `Loose::bone` is the index.
struct TowerStone {
  /// The place in the whole tower, from the middle of the foot.
  Cube cube;
  /// In the faction's color.
  bool dyed = false;
  /// As Limbs::Part::health.
  uint32_t health = 0;
};

/// The same stones in the same order for all colors.
std::vector<TowerStone> TowerStones(Color faction, Color rock);

/// A tower in the faction's colors without the stones it has lost, or the stump
/// once fallen. `Figure::loose` has the stones that are off.
std::vector<Cube> TowerCubes(const Figure& figure, Color rock);

/// Where the stone is in the whole tower, in the world.
Placing StoneIn(const Figure& figure, const TowerStone& stone);

/// For Fx::Raise(), as the tower falls.
skills::Fx TowerDust(Color rock);

/// For Limbs::LearnTower().
std::vector<Limbs::Part> StonePartsOf(const std::vector<TowerStone>& stones);
std::vector<std::vector<Vector3>> StumpShapes();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TOWERS_H_
