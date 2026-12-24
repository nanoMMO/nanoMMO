#ifndef NANOMMO_CLIENT_SCENERY_CREEPERS_H_
#define NANOMMO_CLIENT_SCENERY_CREEPERS_H_

#include <array>
#include <cstdint>
#include <functional>
#include <span>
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

/// A face of a wall for plants to climb. In meters, `along` runs beside it,
/// `up` is from its foot and `out` from the line that At() starts on.
///
/// ```
///   line      Face   Surface
///    |---------|--------|     out ->
///              stone    blocks that stand out
/// ```
class Trellis {
 public:
  virtual ~Trellis() = default;

  virtual float length() const = 0;
  /// Stretches without a gate.
  virtual std::span<const WallLine::Run> runs() const = 0;

  virtual Vector3 At(float along, float out, float up) const = 0;
  /// Unit vectors, away from the face and toward higher values of `along`.
  virtual Vector3 Outward(float along) const = 0;
  virtual Vector3 Along(float along) const = 0;

  virtual float Face(float up) const = 0;
  virtual float Surface(float along, float up) const = 0;
  virtual float Top(float along) const = 0;
  /// Plants grow over the top and hang from it, or else stop below it.
  virtual bool Crested() const = 0;
  /// Has ground for a plant at its foot.
  virtual bool Stands(float along) const = 0;
};

/// Stems that climb from the foot, with leaves in clumps. The same for the same
/// seed.
void GrowCreepers(const Trellis& trellis, const world::Creeper& creeper,
                  uint32_t seed, const LeafSink& sink);

/// On both sides of a town's wall, with fewer inside.
void GrowCreepers(const WallLine& line, const WallShape& shape,
                  const world::StoneWall& wall, const LeafSink& sink);

/// Grass, ferns and flowers in a joint, `up` the outer face.
void GrowTuft(const WallLine& line, const WallShape& shape, uint32_t seed,
              float along, float up, const LeafSink& sink);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CREEPERS_H_
