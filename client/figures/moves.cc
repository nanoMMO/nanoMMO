#include "client/figures/moves.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <raymath.h>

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

Matrix ToMatrix(const Transform& t) {
  return MatrixMultiply(
      MatrixMultiply(MatrixScale(t.scale.x, t.scale.y, t.scale.z),
                     QuaternionToMatrix(t.rotation)),
      MatrixTranslate(t.translation.x, t.translation.y, t.translation.z));
}

void Skin(Model& model, int bone) {
  model.boneMatrices[bone] =
      MatrixMultiply(MatrixInvert(ToMatrix(model.skeleton.bindPose[bone])),
                     ToMatrix(model.currentPose[bone]));
}

Vector3 Beside(Vector3 way, Vector3 axis) {
  return Vector3Normalize(
      Vector3Subtract(way, Vector3Scale(axis, Vector3DotProduct(way, axis))));
}

}  // namespace

Joints FindJoints(const Model& model) {
  Joints joints;
  joints.fill(-1);
  for (std::size_t joint = 0; joint < kJointBones.size(); ++joint) {
    for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
         ++bone) {
      if (std::strcmp(model.skeleton.bones[bone].name, kJointBones[joint]) ==
          0) {
        joints[joint] = bone;
      }
    }
  }
  return joints;
}

Bend BendAt(const skills::Move& move, float ms) {
  skills::Key from;
  skills::Key to;
  float t = 1.0f;
  for (const skills::Key& key : move.keys()) {
    to = key;
    if (ms < key.at_ms()) {
      const float span = static_cast<float>(key.at_ms() - from.at_ms());
      t = span > 0.0f ? Eased(key.ease(), (ms - from.at_ms()) / span) : 1.0f;
      break;
    }
    from = key;
  }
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
  bend.shift = {0.0f, Lerp(from.lift(), to.lift(), t),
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

void Turn(const Bend& bend, const Joints& joints, float metre,
          const ModelSkeleton& skeleton, Transform* pose) {
  const int count = static_cast<int>(skeleton.boneCount);
  std::vector<Quaternion> turn(count, QuaternionIdentity());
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
  const std::vector<Transform> clip(pose, pose + count);
  // A parent comes before its bones, and is in place by then.
  std::vector<Quaternion> turned(count, QuaternionIdentity());
  for (int bone = 0; bone < count; ++bone) {
    const int parent = skeleton.bones[bone].parent;
    if (parent < 0) {
      pose[bone].translation =
          Vector3Add(clip[bone].translation, Vector3Scale(bend.shift, metre));
      turned[bone] = turn[bone];
    } else {
      const Vector3 reach =
          Vector3Subtract(clip[bone].translation, clip[parent].translation);
      pose[bone].translation =
          Vector3Add(pose[parent].translation,
                     Vector3RotateByQuaternion(reach, turned[parent]));
      turned[bone] = QuaternionMultiply(turned[parent], turn[bone]);
    }
    pose[bone].rotation = QuaternionMultiply(turned[bone], clip[bone].rotation);
  }
}

void Apply(const Bend& bend, const Joints& joints, float metre, Model& model) {
  Turn(bend, joints, metre, model.skeleton, model.currentPose);
  for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
       ++bone) {
    Skin(model, bone);
  }
}

void Reach(const ArmBones& arm, Vector3 held, Vector3 to,
           const std::array<Vector3, 2>& elbow, float share, Model& model) {
  Transform& upper = model.currentPose[arm.upper];
  Transform& lower = model.currentPose[arm.lower];
  Transform& hand = model.currentPose[arm.hand];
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
    Skin(model, moved);
  }
}

}  // namespace nanommo
