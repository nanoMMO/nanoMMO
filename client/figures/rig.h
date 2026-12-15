#ifndef NANOMMO_CLIENT_FIGURES_RIG_H_
#define NANOMMO_CLIENT_FIGURES_RIG_H_

#include <raylib.h>

#include <vector>

#include "common/content/rig.pb.h"

namespace nanommo {

/// A model of the joints, with no mesh yet: a bone for each joint, parent
/// first, resting where the joint is, in metres, unturned. Dress gives it its
/// body.
Model RigModel(const std::vector<rig::Joint>& joints);

/// The rig's idle, walk, run and death as raylib clips for a model, 60 frames a
/// second in protocol order. Loops end on their first frame, the death on two
/// lying ones with the body above ground. Free with UnloadModelAnimations.
ModelAnimation* Bake(const rig::Rig& rig, const Model& model, int* count);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_RIG_H_
