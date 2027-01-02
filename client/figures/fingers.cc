#include "client/figures/fingers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/moves.h"
#include "client/figures/solids.h"

namespace nanommo {

namespace {

// Meters from the wrist along the hand, where the fingers and their tips start
// and stop to share the motion of what's before them.
constexpr float kKnuckles = 0.047f;
constexpr float kFingers = 0.119f;
constexpr float kMiddle = 0.093f;
constexpr float kTips = 0.14f;

// Of a limb. A thumb starts beside the palm.
constexpr float kFingerFrom = 0.039f;
constexpr float kThumbFrom = 0.022f;

// Degrees, at ease and round a grip.
constexpr Vector2 kFingersBend = {16.0f, 88.0f};
constexpr Vector2 kTipsBend = {24.0f, 92.0f};

// Of the left hand in the bind pose, with the fingers along x and the palm
// down. The back of the hand faces a little to the front.
constexpr Vector3 kAcross = {0.0f, -0.39f, 0.92f};
constexpr Vector3 kThumbFolded = {0.045f, -0.08f, 0.01f};

float Along(float from, float to, float x) {
  return std::clamp((x - from) / (to - from), 0.0f, 1.0f);
}

void Move(figures::Offset& at, Vector3 by) {
  at.set_x(at.x() + by.x);
  at.set_y(at.y() + by.y);
  at.set_z(at.z() + by.z);
}

}  // namespace

std::array<HandBones, 2> FindHands(const Model& model) {
  const auto hand = [&model](const std::string& side) {
    const auto bone = [&](const char* name) {
      return BoneNamed(model, (side + name).c_str());
    };
    return HandBones{.hand = bone("Hand"),
                     .fingers = bone("Fingers"),
                     .tips = bone("Fingertips"),
                     .thumb = bone("Thumb")};
  };
  return {hand("Right"), hand("Left")};
}

std::vector<figures::Part> OntoFingers(const Model& model,
                                       std::vector<figures::Part> parts,
                                       float metre) {
  for (const std::string side : {"Right", "Left"}) {
    const std::string hand = side + "Hand";
    const std::string fingers = side + "Fingers";
    const std::string tips = side + "Fingertips";
    const std::string thumb = side + "Thumb";
    if (BoneNamed(model, thumb.c_str()) < 0) {
      continue;
    }
    const auto from_joint = [&](const std::string& joint) {
      const Transform* bind = model.skeleton.bindPose;
      return Vector3Scale(
          Vector3Subtract(bind[BoneNamed(model, hand.c_str())].translation,
                          bind[BoneNamed(model, joint.c_str())].translation),
          1.0f / metre);
    };
    const float out = side == "Left" ? 1.0f : -1.0f;
    for (figures::Part& part : parts) {
      if (part.bone() != hand) {
        continue;
      }
      if (part.shape() == figures::Part::SHAPE_LIMB) {
        const figures::Offset& from = part.from_offset();
        if (!part.from().empty() && part.from() != hand) {
          continue;
        }
        part.set_from(hand);
        if (from.z() > kThumbFrom) {
          part.set_bone(thumb);
        } else if (out * from.x() > kFingerFrom) {
          part.set_bone(fingers);
        }
        continue;
      }
      for (figures::Ring& ring : *part.mutable_shell()->mutable_rings()) {
        if (!ring.bone().empty() || !ring.with().empty()) {
          continue;
        }
        const float x = out * ring.at().x();
        const float bends = Along(kKnuckles, kFingers, x);
        const float folds = Along(kMiddle, kTips, x);
        if (folds >= 1.0f) {
          ring.set_bone(tips);
          Move(*ring.mutable_at(), from_joint(tips));
        } else if (folds > 0.0f) {
          ring.set_bone(fingers);
          Move(*ring.mutable_at(), from_joint(fingers));
          ring.set_with(tips);
          ring.set_share(folds);
        } else if (bends > 0.0f) {
          ring.set_with(fingers);
          ring.set_share(bends);
        }
      }
    }
  }
  return parts;
}

void Curl(const HandBones& bones, int hand, float grip, Model& model) {
  if (bones.hand < 0 || bones.fingers < 0 || bones.tips < 0 ||
      bones.thumb < 0) {
    return;
  }
  const float side = hand == 0 ? -1.0f : 1.0f;
  const Transform* bind = model.skeleton.bindPose;
  Transform* pose = model.currentPose;
  const auto bend = [&](int bone, int parent, Quaternion by) {
    const Transform& on = pose[parent];
    pose[bone].translation = Vector3Add(
        on.translation,
        Vector3RotateByQuaternion(
            Vector3Subtract(bind[bone].translation, bind[parent].translation),
            on.rotation));
    pose[bone].rotation = QuaternionMultiply(on.rotation, by);
    SkinBone(model, bone);
  };
  const auto across = [&](Vector2 degrees) {
    return QuaternionFromAxisAngle(
        kAcross, -side * std::lerp(degrees.x, degrees.y, grip) * DEG2RAD);
  };
  bend(bones.fingers, bones.hand, across(kFingersBend));
  bend(bones.tips, bones.fingers, across(kTipsBend));
  const Vector3 folded{side * kThumbFolded.x, kThumbFolded.y, kThumbFolded.z};
  const Vector3 straight{side * 0.078f, -0.026f, 0.047f};
  bend(
      bones.thumb, bones.hand,
      QuaternionSlerp(QuaternionIdentity(),
                      QuaternionFromVector3ToVector3(Vector3Normalize(straight),
                                                     Vector3Normalize(folded)),
                      grip));
}

}  // namespace nanommo
