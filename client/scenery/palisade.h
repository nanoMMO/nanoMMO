#ifndef NANOMMO_CLIENT_SCENERY_PALISADE_H_
#define NANOMMO_CLIENT_SCENERY_PALISADE_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The alpha of wood, which the world's shader gives a grain.
inline constexpr unsigned char kWood = 254;

/// A part of a wall, and the place that says which chunk it goes in.
struct Piece {
  Vector3 at;
  std::vector<Face> faces;
};

/// The wall round the land's town, if it has one of logs.
std::vector<Piece> Palisade(const Terrain& terrain, const world::Town& town);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_PALISADE_H_
