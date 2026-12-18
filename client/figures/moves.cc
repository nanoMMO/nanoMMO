#include "client/figures/moves.h"

#include <raymath.h>

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "common/content/skills.h"

namespace nanommo {

namespace {

// The key's turns, by joint, in degrees: none for a joint it leaves alone.
// A turn of a bone by its name is the bone's alone.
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

// The key's turns of bones by their names, in degrees.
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
  // Before the first key, it's the clip's own pose: a key with no turns.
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
  // A bone one key leaves alone is as the clip has it there.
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
  // A bone the bend names, which a figure without it does without.
  for (const auto& [name, by] : bend.bones) {
    for (int bone = 0; bone < count; ++bone) {
      if (name == skeleton.bones[bone].name) {
        turn[bone] = QuaternionMultiply(turn[bone], by);
        break;
      }
    }
  }
  const std::vector<Transform> clip(pose, pose + count);
  // Each bone comes after the one it hangs from, so by the time we get to a
  // bone, its parent's in place, and turned by every joint above it.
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
    // What the GPU skins with: from where the bone was bound to where it is.
    model.boneMatrices[bone] =
        MatrixMultiply(MatrixInvert(ToMatrix(model.skeleton.bindPose[bone])),
                       ToMatrix(model.currentPose[bone]));
  }
}

}  // namespace nanommo
