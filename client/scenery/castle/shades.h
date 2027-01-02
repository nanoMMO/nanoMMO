#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_SHADES_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_SHADES_H_

#include <array>
#include <functional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/castle/masonry.h"
#include "common/content/castle.h"

namespace nanommo {

/// An upright shape between a room and the lights, a box or, if round, a
/// cylinder of half.x about the middle.
struct Blocker {
  Vector3 middle;
  Vector3 half;
  bool round = false;

  /// The radius it fits in from above.
  float Around() const;
  Vector3 Closest(Vector3 at) const;
  /// In meters from the surface, below 0 inside.
  float Off(Vector3 at) const;
  /// Where a line is deepest in it, as a share of `way` from 0 to 1, or closest
  /// to it for one that passes.
  float Deepest(Vector3 from, Vector3 way) const;
};

/// The blockers round a light, by the way they lie from it.
class Shadow {
 public:
  /// Of a light `wide` meters across, for places up to `reach` from it.
  Shadow(Vector3 light, float wide, float reach,
         const std::vector<Blocker>& blockers);

  /// The share of the light that arrives, with an edge that is softer further
  /// from the blocker. A blocker round the place or the light is left out.
  float Reaches(Vector3 at) const;

 private:
  static constexpr int kWays = 64;
  /// The one of ways_ for what lies that way from the light, seen from above.
  static int WayOf(Vector2 way);

  struct Near {
    Blocker blocker;
    // From the light to the closest point of it and in meters from above.
    float from;
    // The radius it fits in.
    float around;
  };

  Vector3 light_;
  float wide_;
  std::array<std::vector<Near>, kWays> ways_;
};

/// What stands in a castle's rooms and shades them, such as furniture,
/// pillars and statues.
std::vector<Blocker> BlockersOf(const CastlePlan& plan);

/// The share of all light that is left on a face close to a blocker.
float Beside(const std::vector<Blocker>& blockers, Vector3 at, Vector3 normal);

/// The share of the sky and the torchlight at a place with a normal. Several
/// threads ask at once.
using LightAt = std::function<Vector2(Vector3 at, Vector3 normal)>;

/// Gives these corners their light.
void LightCorners(Masonry& masonry, std::span<const int> corners,
                  const LightAt& light);

/// A lit copy. Splits the edges of floors, boards and cloth along which the
/// light bends, down to about a quarter meter.
/// The choice depends on the edge alone, and two faces that share one split it
/// alike.
Masonry Refined(const Masonry& masonry, const LightAt& light);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_SHADES_H_
