#ifndef NANOMMO_CLIENT_SCENERY_PALISADE_H_
#define NANOMMO_CLIENT_SCENERY_PALISADE_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The alpha of a colour that's wood, which the world's shader gives a grain
/// and draws as solid.
inline constexpr unsigned char kWood = 254;

/// Part of a wall, and where it stands, which says which square of the ground
/// it's drawn with.
struct Piece {
  Vector3 at;
  std::vector<Face> faces;
};

/// The wall round the land's town, if it has one of logs, sharpened, in
/// bundles that lean out and fan apart, with a way in at each side between
/// upright posts, and rails along its inside, as the town's entry in the
/// world file says.
std::vector<Piece> Palisade(const Terrain& terrain, const world::Town& town);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_PALISADE_H_
