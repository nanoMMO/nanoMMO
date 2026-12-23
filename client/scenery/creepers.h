#ifndef NANOMMO_CLIENT_SCENERY_CREEPERS_H_
#define NANOMMO_CLIENT_SCENERY_CREEPERS_H_

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/wall_line.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// The alpha of a leaf on a wall, for world.frag.
inline constexpr unsigned char kCreeping = 248;

/// A triangle of a plant on a wall.
struct Leaf {
  Face face;
  /// What the styles shade it by, which is the normal of the mass of leaves
  /// it's a part of.
  Vector3 normal{};
  /// Displacement of the corners by the wind. Meters.
  std::array<float, 3> sway{};
};

/// Takes a leaf at a place along the wall.
using LeafSink = std::function<void(float along, const Leaf& leaf)>;

/// Stems that climb the wall from its foot and hang over its top, on the
/// outside, and fewer inside the town.
void GrowCreepers(const WallLine& line, const WallShape& shape,
                  const world::StoneWall& wall, const LeafSink& sink);

/// Grass, ferns and flowers in a joint, `up` the outer face.
void GrowTuft(const WallLine& line, const WallShape& shape, uint32_t seed,
              float along, float up, const LeafSink& sink);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CREEPERS_H_
