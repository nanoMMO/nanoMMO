#ifndef NANOMMO_CLIENT_FIGURES_RIG_H_
#define NANOMMO_CLIENT_FIGURES_RIG_H_

#include <vector>

#include <raylib.h>

#include "common/content/rig.pb.h"

namespace nanommo {

/// A bone for each joint, parent first, in meters and unturned, without a mesh.
Model RigModel(const std::vector<rig::Joint>& joints);

/// The players' rig with a round back and hanging arms, and the head up.
///
/// ```
///     o         __o     gaze ahead
///     |        /  |
///     |   ->  (   |     back bent by `degrees`
///    / \       / \
/// ```
rig::Rig Hunched(rig::Rig rig, float degrees);

/// 60 frames a second, in protocol order. Free with UnloadModelAnimations.
ModelAnimation* Bake(const rig::Rig& rig, const Model& model, int* count);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_RIG_H_
