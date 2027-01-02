#ifndef NANOMMO_CLIENT_SCENERY_FIRS_H_
#define NANOMMO_CLIENT_SCENERY_FIRS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>
#include "google/protobuf/repeated_ptr_field.h"

#include "client/render/triangles.h"
#include "client/scenery/leafage.h"
#include "client/scenery/roots.h"
#include "client/scenery/shapes.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// Where the decorations of a tree or a building go, in the land's meters.
struct Dressing {
  Vector3 top{};
  /// From the tier's top to the bough's tip, with the middle of the tier.
  struct Bough {
    Vector3 top{};
    Vector3 tip{};
    Vector3 inside{};
    int tier = 0;
    int round = 0;
  };
  std::vector<Bough> boughs;
  /// The tiers of a fir, for the needles.
  std::vector<LeafClump> tiers;
  /// The presents lie from presents to presents + spread out.
  float presents = 1.0f;
  float spread = 0.4f;
  float ground = 0.0f;
  Butt butt;
};

/// Length of a spray of needles, in meters.
float SprayOf(const world::Fir& fir);

/// In meters, the ground lies `under` the frame, players come as near as
/// `solid`, and lift is extra length.
Dressing AddFir(std::vector<Face>& faces, const world::Fir& fir,
                const Frame& frame, float under, float solid, uint32_t seed,
                float lift = 0.0f);

/// The index sets it twinkling out of step with the neighbors.
void AddBulb(std::vector<Face>& faces, Vector3 at, float radius, Color color,
             int index);

/// Adds the decorations that a tree or a building wears.
void AddDecorations(
    std::vector<Face>& faces,
    const google::protobuf::RepeatedPtrField<world::Decoration>& decorations,
    const Dressing& dressing, const Frame& frame, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FIRS_H_
