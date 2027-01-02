#ifndef NANOMMO_CLIENT_FIGURES_MOVES_H_
#define NANOMMO_CLIENT_FIGURES_MOVES_H_

#include <array>
#include <bitset>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/rig.pb.h"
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
  /// Leaves a pose as it is.
  Bend();

  std::array<Quaternion, kJointBones.size()> turns;
  std::vector<std::pair<std::string, Quaternion>> bones;
  Vector3 shift{0.0f, 0.0f, 0.0f};
};

/// raylib has the bones of a vertex in bytes.
inline constexpr std::size_t kMostBones = 256;

/// By bone.
using Hinges = std::bitset<kMostBones>;

Joints FindJoints(const Model& model);

/// The bones of joints with rig::Joint.hinge.
Hinges FindHinges(const rig::Rig& rig, const Model& model);

/// ms into the move, between the keys either side.
Bend BendAt(const skills::Move& move, float ms);

/// One bend, then the other over it.
Bend Both(const Bend& first, const Bend& then);

/// From one bend at 0 to the other at 1, the short way round.
Bend Mix(const Bend& from, const Bend& to, float share);

/// A joint takes the bones on it along. `metre` is a meter in model units.
void Turn(const Bend& bend, const Joints& joints, float metre,
          const ModelSkeleton& skeleton, Transform* pose,
          const Hinges& hinges = {});

/// By bone. Slides move a joint in the parent's frame, in model units.
void Turn(std::span<const Quaternion> turns, std::span<const Vector3> slides,
          const ModelSkeleton& skeleton, Transform* pose,
          const Hinges& hinges = {});

/// Poses the bones between two clips, at frames of theirs. SkinBones() works
/// out the matrices.
void Blend(const ModelAnimation& from, float from_frame,
           const ModelAnimation& to, float to_frame, float blend, Model& model);

/// Works out the matrices the GPU skins with from the current pose.
void SkinBones(Model& model);

/// Of one bone.
void SkinBone(Model& model, int bone);

/// Also works out the matrices the GPU skins with.
void Apply(const Bend& bend, const Joints& joints, float metre, Model& model);

/// By bones, from the shoulder down.
struct ArmBones {
  int upper = -1;
  int lower = -1;
  int hand = -1;
};

/// Bends the arm for what's at `held` to be at `to`, as far as it reaches. The
/// elbow turns from where it points at a share of 0, by way of the first of
/// `elbow`, to the second at 1.
void Reach(const ArmBones& arm, Vector3 held, Vector3 to,
           const std::array<Vector3, 2>& elbow, float share, Model& model);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_MOVES_H_
