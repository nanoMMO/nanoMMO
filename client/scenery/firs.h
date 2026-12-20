#ifndef NANOMMO_CLIENT_SCENERY_FIRS_H_
#define NANOMMO_CLIENT_SCENERY_FIRS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>
#include "google/protobuf/repeated_ptr_field.h"

#include "client/render/triangles.h"
#include "client/scenery/shapes.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// Where what a tree or a building wears goes, in the land's metres.
struct Dressing {
  /// The top, which a star stands on.
  Vector3 top{};
  /// A bough of a fir, from its tier's top out to its tip, which lights
  /// hang along and a bauble under, with the middle of its tier under it.
  struct Bough {
    Vector3 top{};
    Vector3 tip{};
    Vector3 inside{};
    /// Its tier, from the lowest, and its place round the tier.
    int tier = 0;
    int round = 0;
  };
  std::vector<Bough> boughs;
  /// How far from the middle the presents lie, from `presents` out to
  /// `presents + spread`, and how far below the frame's origin their ground
  /// is.
  float presents = 1.0f;
  float spread = 0.4f;
  float ground = 0.0f;
};

/// Adds a fir standing at the frame's origin, its trunk reaching `foot`
/// metres down past it into the ground, and its boughs lifted `lift` metres
/// higher on a longer bare trunk, with the seed's dice turning its tiers and
/// shading them, and gives where its decorations go.
Dressing AddFir(std::vector<Face>& faces, const world::Fir& fir,
                const Frame& frame, float foot, uint32_t seed,
                float lift = 0.0f);

/// Adds the decorations, filled in, which a tree or a building wears where
/// the dressing says, a star on its top, presents round its foot, and lights
/// and baubles on a fir's boughs, with the seed's dice placing the presents.
void AddDecorations(
    std::vector<Face>& faces,
    const google::protobuf::RepeatedPtrField<world::Decoration>& decorations,
    const Dressing& dressing, const Frame& frame, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FIRS_H_
