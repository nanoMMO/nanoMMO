#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_IVY_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_IVY_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/creepers.h"
#include "common/content/castle.pb.h"

namespace nanommo {

/// The leaves on a few meters of a wall, for one chunk.
struct IvyPatch {
  Vector3 at{};
  std::vector<Leaf> leaves;
};

/// Creepers up the outer walls, the ramparts and the towers, in the color of
/// the castle's look, which leave the doors and the windows free.
std::vector<IvyPatch> CastleIvy(const castle::Castle& castle);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_IVY_H_
