#ifndef NANOMMO_CLIENT_FIGURES_MOVES_H_
#define NANOMMO_CLIENT_FIGURES_MOVES_H_

#include <array>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/skills.pb.h"

namespace nanommo {

/// In the order of the joints.
inline constexpr std::array<const char*, 13> kJointBones = {
    "Hips",         "Spine",     "Spine2",  "Head",        "RightArm",
    "RightForeArm", "RightHand", "LeftArm", "LeftForeArm", "RightUpLeg",
    "RightLeg",     "LeftUpLeg", "LeftLeg"};

/// By joint, or -1 for one the model doesn't have.
using Joints = std::array<int, kJointBones.size()>;

/// A move at one moment, with the shift in meters.
struct Bend {
  std::array<Quaternion, kJointBones.size()> turns;
  std::vector<std::pair<std::string, Quaternion>> bones;
  Vector3 shift{0.0f, 0.0f, 0.0f};
};

Joints FindJoints(const Model& model);

/// ms into the move, between the keys either side.
Bend BendAt(const skills::Move& move, float ms);

/// One bend, then the other over it.
Bend Both(const Bend& first, const Bend& then);

/// A joint takes its bones with it. `metre` is a meter in model units.
void Turn(const Bend& bend, const Joints& joints, float metre,
          const ModelSkeleton& skeleton, Transform* pose);

/// Also works out the matrices the GPU skins with.
void Apply(const Bend& bend, const Joints& joints, float metre, Model& model);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_MOVES_H_
