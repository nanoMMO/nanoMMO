#include "client/figures/moves.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"
#include "common/content/rig.h"
#include "common/content/skills.h"

namespace nanommo {

namespace {

// In degrees, by joint.
std::array<Vector3, kJointBones.size()> Angles(const skills::Key& key) {
  std::array<Vector3, kJointBones.size()> angles{};
  for (const skills::Turn& turn : key.turns()) {
    if (turn.bone().empty() && turn.joint() >= 0 &&
        turn.joint() < std::ssize(angles)) {
      angles[turn.joint()] = {turn.pitch(), turn.yaw(), turn.roll()};
    }
  }
  return angles;
}

std::map<std::string, Vector3> BoneAngles(const skills::Key& key) {
  std::map<std::string, Vector3> angles;
  for (const skills::Turn& turn : key.turns()) {
    if (!turn.bone().empty()) {
      angles[turn.bone()] = {turn.pitch(), turn.yaw(), turn.roll()};
    }
  }
  return angles;
}

// Between two frames of a clip that loops.
class Sampler {
 public:
  Sampler(const ModelAnimation& clip, float frame)
      : share_(frame - std::floor(frame)) {
    const int first = static_cast<int>(frame) % clip.keyframeCount;
    from_ = clip.keyframePoses[first];
    to_ = clip.keyframePoses[(first + 1) % clip.keyframeCount];
  }

  Transform At(int bone) const {
    const Transform& from = from_[bone];
    const Transform& to = to_[bone];
    return {
        .translation = Vector3Lerp(from.translation, to.translation, share_),
        .rotation = QuaternionNlerp(from.rotation, to.rotation, share_),
        .scale = {1.0f, 1.0f, 1.0f}};
  }

 private:
  const Transform* from_ = nullptr;
  const Transform* to_ = nullptr;
  float share_ = 0.0f;
};

Vector3 Beside(Vector3 way, Vector3 axis) {
  return Vector3Normalize(
      Vector3Subtract(way, Vector3Scale(axis, Vector3DotProduct(way, axis))));
}

}  // namespace

Joints FindJoints(const Model& model) {
  Joints joints;
  for (std::size_t joint = 0; joint < kJointBones.size(); ++joint) {
    joints[joint] = BoneNamed(model, kJointBones[joint]);
  }
  return joints;
}

Hinges FindHinges(const rig::Rig& rig, const Model& model) {
  Hinges hinges;
  for (const rig::Joint& joint : Skeleton(rig, -1)) {
    const int bone = BoneNamed(model, joint.name().c_str());
    if (joint.hinge() && bone >= 0) {
      hinges.set(bone);
    }
  }
  return hinges;
}

Bend::Bend() { turns.fill(QuaternionIdentity()); }

Bend BendAt(const skills::Move& move, float ms) {
  const skills::Key* first = &skills::Key::default_instance();
  const skills::Key* second = first;
  float t = 1.0f;
  for (const skills::Key& key : move.keys()) {
    second = &key;
    if (ms < key.at_ms()) {
      const float span = static_cast<float>(key.at_ms() - first->at_ms());
      t = span > 0.0f ? Eased(key.ease(), (ms - first->at_ms()) / span) : 1.0f;
      break;
    }
    first = &key;
  }
  const skills::Key& from = *first;
  const skills::Key& to = *second;
  const auto before = Angles(from);
  const auto after = Angles(to);
  Bend bend;
  for (std::size_t joint = 0; joint < bend.turns.size(); ++joint) {
    const Vector3 angle =
        Vector3Scale(Vector3Lerp(before[joint], after[joint], t), DEG2RAD);
    bend.turns[joint] = QuaternionFromEuler(angle.x, angle.y, angle.z);
  }
  std::map<std::string, Vector3> bones_before = BoneAngles(from);
  const std::map<std::string, Vector3> bones_after = BoneAngles(to);
  for (const auto& [bone, angle] : bones_after) {
    bones_before.try_emplace(bone, Vector3{0.0f, 0.0f, 0.0f});
  }
  for (const auto& [bone, before_angle] : bones_before) {
    const auto after_angle = bones_after.find(bone);
    const Vector3 angle =
        Vector3Scale(Vector3Lerp(before_angle,
                                 after_angle != bones_after.end()
                                     ? after_angle->second
                                     : Vector3{0.0f, 0.0f, 0.0f},
                                 t),
                     DEG2RAD);
    bend.bones.emplace_back(bone,
                            QuaternionFromEuler(angle.x, angle.y, angle.z));
  }
  bend.shift = {Lerp(from.aside(), to.aside(), t),
                Lerp(from.lift(), to.lift(), t),
                Lerp(from.ahead(), to.ahead(), t)};
  return bend;
}

Bend Both(const Bend& first, const Bend& then) {
  Bend both = first;
  for (std::size_t joint = 0; joint < both.turns.size(); ++joint) {
    both.turns[joint] =
        QuaternionMultiply(first.turns[joint], then.turns[joint]);
  }
  both.bones.insert(both.bones.end(), then.bones.begin(), then.bones.end());
  both.shift = Vector3Add(first.shift, then.shift);
  return both;
}

Bend Mix(const Bend& from, const Bend& to, float share) {
  Bend mix = from;
  for (std::size_t joint = 0; joint < mix.turns.size(); ++joint) {
    mix.turns[joint] =
        QuaternionSlerp(from.turns[joint], to.turns[joint], share);
  }
  for (const auto& [bone, turn] : to.bones) {
    if (!std::ranges::contains(mix.bones, bone,
                               &std::pair<std::string, Quaternion>::first)) {
      mix.bones.emplace_back(bone, QuaternionIdentity());
    }
  }
  for (auto& [bone, turn] : mix.bones) {
    const auto goal = std::ranges::find(
        to.bones, bone, &std::pair<std::string, Quaternion>::first);
    turn = QuaternionSlerp(
        turn, goal != to.bones.end() ? goal->second : QuaternionIdentity(),
        share);
  }
  mix.shift = Vector3Lerp(from.shift, to.shift, share);
  return mix;
}

void Turn(const Bend& bend, const Joints& joints, float metre,
          const ModelSkeleton& skeleton, Transform* pose,
          const Hinges& hinges) {
  const int count = static_cast<int>(skeleton.boneCount);
  std::array<Quaternion, kMostBones> turn;
  std::fill_n(turn.begin(), count, QuaternionIdentity());
  for (std::size_t joint = 0; joint < joints.size(); ++joint) {
    if (joints[joint] >= 0) {
      turn[joints[joint]] = bend.turns[joint];
    }
  }
  for (const auto& [name, by] : bend.bones) {
    for (int bone = 0; bone < count; ++bone) {
      if (name == skeleton.bones[bone].name) {
        turn[bone] = QuaternionMultiply(turn[bone], by);
        break;
      }
    }
  }
  std::array<Vector3, kMostBones> slides{};
  slides[0] = Vector3Scale(bend.shift, metre);
  Turn(turn, slides, skeleton, pose, hinges);
}

void Turn(std::span<const Quaternion> turns, std::span<const Vector3> slides,
          const ModelSkeleton& skeleton, Transform* pose,
          const Hinges& hinges) {
  const int count = static_cast<int>(skeleton.boneCount);
  std::array<Transform, kMostBones> clip;
  std::copy_n(pose, count, clip.begin());
  // A parent comes before the bones on it, and is in place by then.
  std::array<Quaternion, kMostBones> turned;
  for (int bone = 0; bone < count; ++bone) {
    const int parent = skeleton.bones[bone].parent;
    const Quaternion stands = clip[bone].rotation;
    const Quaternion turn =
        hinges[bone]
            ? QuaternionMultiply(QuaternionMultiply(stands, turns[bone]),
                                 QuaternionInvert(stands))
            : turns[bone];
    if (parent < 0) {
      pose[bone].translation = Vector3Add(clip[bone].translation, slides[bone]);
      turned[bone] = turn;
    } else {
      const Vector3 reach = Vector3Add(
          Vector3Subtract(clip[bone].translation, clip[parent].translation),
          slides[bone]);
      pose[bone].translation =
          Vector3Add(pose[parent].translation,
                     Vector3RotateByQuaternion(reach, turned[parent]));
      turned[bone] = QuaternionMultiply(turned[parent], turn);
    }
    pose[bone].rotation = QuaternionMultiply(turned[bone], stands);
  }
}

void Blend(const ModelAnimation& from, float from_frame,
           const ModelAnimation& to, float to_frame, float blend,
           Model& model) {
  const Sampler before(from, from_frame);
  const Sampler after(to, to_frame);
  for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
       ++bone) {
    Transform& pose = model.currentPose[bone];
    if (blend >= 1.0f) {
      pose = after.At(bone);
      continue;
    }
    const Transform start = before.At(bone);
    const Transform end = after.At(bone);
    pose = {
        .translation = Vector3Lerp(start.translation, end.translation, blend),
        .rotation = QuaternionSlerp(start.rotation, end.rotation, blend),
        .scale = {1.0f, 1.0f, 1.0f}};
  }
}

void Apply(const Bend& bend, const Joints& joints, float metre, Model& model) {
  Turn(bend, joints, metre, model.skeleton, model.currentPose);
  SkinBones(model);
}

void SkinBones(Model& model) {
  for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
       ++bone) {
    SkinBone(model, bone);
  }
}

// From the bind pose to the current one. Bones have a scale of 1.
void SkinBone(Model& model, int bone) {
  const Transform& bind = model.skeleton.bindPose[bone];
  const Transform& now = model.currentPose[bone];
  const Quaternion turned =
      QuaternionMultiply(now.rotation, QuaternionInvert(bind.rotation));
  const Vector3 shift = Vector3Subtract(
      now.translation, Vector3RotateByQuaternion(bind.translation, turned));
  Matrix& matrix = model.boneMatrices[bone];
  matrix = QuaternionToMatrix(turned);
  matrix.m12 = shift.x;
  matrix.m13 = shift.y;
  matrix.m14 = shift.z;
}

void Reach(const ArmBones& arm, Vector3 held, Vector3 to,
           const std::array<Vector3, 2>& elbow, float share, Model& model) {
  Transform& upper = model.currentPose[arm.upper];
  Transform& lower = model.currentPose[arm.lower];
  Transform& hand = model.currentPose[arm.hand];
  const Vector3 had = hand.translation;
  const Vector3 shoulder = upper.translation;
  const Vector3 bone = Vector3Subtract(lower.translation, shoulder);
  const Vector3 rest = Vector3Subtract(held, lower.translation);
  const float a = Vector3Length(bone);
  const float b = Vector3Length(rest);
  const Vector3 toward = Vector3Subtract(to, shoulder);
  const Vector3 axis = Vector3Normalize(toward);
  const float gap = std::clamp(Vector3Length(toward),
                               std::abs(a - b) + 0.01f * a, 0.999f * (a + b));
  const float along = (a * a - b * b + gap * gap) / (2.0f * gap);
  const float out = std::sqrt(std::max(a * a - along * along, 0.0f));
  const Vector3 now = Vector3Subtract(held, shoulder);
  const Vector3 pointing = Beside(bone, Vector3Normalize(now));
  const Vector3 side =
      Beside(Vector3Lerp(Vector3Lerp(pointing, elbow[0], share),
                         Vector3Lerp(elbow[0], elbow[1], share), share),
             axis);
  const Vector3 bent =
      Vector3Add(Vector3Scale(axis, along), Vector3Scale(side, out));
  const Quaternion first = QuaternionFromVector3ToVector3(
      Vector3Normalize(bone), Vector3Normalize(bent));
  const Vector3 left = Vector3Subtract(Vector3Scale(axis, gap), bent);
  const Quaternion second = QuaternionMultiply(
      QuaternionFromVector3ToVector3(
          Vector3Normalize(Vector3RotateByQuaternion(rest, first)),
          Vector3Normalize(left)),
      first);
  const Vector3 wrist = Vector3RotateByQuaternion(
      Vector3Subtract(hand.translation, lower.translation), second);
  lower.translation = Vector3Add(shoulder, bent);
  hand.translation = Vector3Add(lower.translation, wrist);
  upper.rotation = QuaternionMultiply(first, upper.rotation);
  lower.rotation = QuaternionMultiply(second, lower.rotation);
  hand.rotation = QuaternionMultiply(second, hand.rotation);
  for (const int moved : {arm.upper, arm.lower, arm.hand}) {
    SkinBone(model, moved);
  }
  // A parent comes before the bones on it.
  std::bitset<kMostBones> fingers;
  for (int bone = arm.hand + 1;
       bone < static_cast<int>(model.skeleton.boneCount); ++bone) {
    const int parent = model.skeleton.bones[bone].parent;
    if (parent != arm.hand && (parent < 0 || !fingers[parent])) {
      continue;
    }
    fingers.set(bone);
    Transform& finger = model.currentPose[bone];
    finger.translation =
        Vector3Add(hand.translation,
                   Vector3RotateByQuaternion(
                       Vector3Subtract(finger.translation, had), second));
    finger.rotation = QuaternionMultiply(second, finger.rotation);
    SkinBone(model, bone);
  }
}

}  // namespace nanommo
