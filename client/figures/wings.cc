#include "client/figures/wings.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"

namespace nanommo {

namespace {

constexpr Vector3 kOut = {1.0f, 0.0f, 0.0f};
constexpr Vector3 kUp = {0.0f, 1.0f, 0.0f};
constexpr Vector3 kAhead = {0.0f, 0.0f, 1.0f};

WingPose PoseOf(const rig::Wings::Pose& pose) {
  return {.open = pose.open(),
          .raise = pose.raise(),
          .curl = pose.curl(),
          .twist = pose.twist(),
          .flex = pose.flex(),
          .spread = pose.spread()};
}

template <typename F>
WingPose Each(F of) {
  return {.open = of(&WingPose::open),
          .raise = of(&WingPose::raise),
          .curl = of(&WingPose::curl),
          .twist = of(&WingPose::twist),
          .flex = of(&WingPose::flex),
          .spread = of(&WingPose::spread)};
}

std::string OnTheRight(std::string joint) {
  if (joint.starts_with("Left")) {
    joint.replace(0, 4, "Right");
  }
  return joint;
}

Quaternion InPlane(float degrees) {
  return QuaternionFromAxisAngle(kUp, -degrees * DEG2RAD);
}

// Across the plane between the left and the right.
Vector3 Mirrored(Vector3 at) { return {-at.x, at.y, at.z}; }

Quaternion Mirrored(Quaternion turn) {
  return {turn.x, -turn.y, -turn.z, turn.w};
}

}  // namespace

WingPose Mix(const WingPose& from, const WingPose& to, float share) {
  return Each([&](auto field) { return Lerp(from.*field, to.*field, share); });
}

FeatheredWings::FeatheredWings(const rig::Wings& wings, const Model& model)
    : stack_(wings.stack()),
      folded_(PoseOf(wings.folded())),
      glide_(PoseOf(wings.glide())),
      sink_(PoseOf(wings.sink())) {
  const ModelSkeleton& skeleton = model.skeleton;
  const auto bone_of = [&](const rig::Wings::Bone& bone) {
    return Bone{.left = BoneNamed(model, bone.joint().c_str()),
                .right = BoneNamed(model, OnTheRight(bone.joint()).c_str()),
                .open = bone.open(),
                .folded = bone.folded()};
  };
  for (const rig::Wings::Bone& bone : wings.arm()) {
    arm_.push_back(bone_of(bone));
  }
  if (arm_.empty()) {
    return;
  }
  body_ = skeleton.bones[arm_[0].left].parent;
  const auto place = [&](int bone) {
    return skeleton.bindPose[bone].translation;
  };
  for (std::size_t i = 0; i + 1 < arm_.size(); ++i) {
    lengths_.push_back(
        Vector3Distance(place(arm_[i].left), place(arm_[i + 1].left)));
  }
  for (const rig::Wings::Bone& feather : wings.feathers()) {
    Bone& bone = feathers_.emplace_back(bone_of(feather));
    const int parent = skeleton.bones[bone.left].parent;
    const auto on = static_cast<std::size_t>(
        std::ranges::find(arm_, parent, &Bone::left) - arm_.begin());
    if (on < lengths_.size()) {
      bone.along =
          static_cast<float>(on) +
          Vector3Distance(place(parent), place(bone.left)) / lengths_[on];
    }
  }
  for (const rig::Wings::Pose& key : wings.beat()) {
    beat_.push_back({.at = key.at(), .pose = PoseOf(key)});
  }
}

// A cubic through the keys, with the slope at each from those beside it.
WingPose FeatheredWings::Beat(float at) const {
  const auto count = static_cast<int>(beat_.size());
  if (count == 0) {
    return glide_;
  }
  const auto key = [&](int i) {
    Key wrapped = beat_[(i + count) % count];
    wrapped.at += i < 0 ? -1.0f : i >= count ? 1.0f : 0.0f;
    return wrapped;
  };
  int next = 0;
  while (next < count && beat_[next].at <= at) {
    ++next;
  }
  const Key a = key(next - 2);
  const Key b = key(next - 1);
  const Key c = key(next);
  const Key d = key(next + 1);
  const float span = c.at - b.at;
  const float t = (at - b.at) / span;
  const float t2 = t * t;
  const float t3 = t2 * t;
  return Each([&](auto field) {
    const float from = b.pose.*field;
    const float to = c.pose.*field;
    const float leaves = span * (to - a.pose.*field) / (c.at - a.at);
    const float arrives = span * (d.pose.*field - from) / (d.at - b.at);
    return (2 * t3 - 3 * t2 + 1) * from + (t3 - 2 * t2 + t) * leaves +
           (-2 * t3 + 3 * t2) * to + (t3 - t2) * arrives;
  });
}

WingPose FeatheredWings::Flying(float beats, float deep, float sinks) const {
  const WingPose held = Mix(glide_, sink_, sinks);
  return beat_.empty() ? held
                       : Mix(held, Beat(beats - std::floor(beats)), deep);
}

void FeatheredWings::Pose(const WingPose& pose, const ModelSkeleton& skeleton,
                          Transform* bones) const {
  if (arm_.empty()) {
    return;
  }
  const Transform& body = bones[body_];
  const Vector3 from = skeleton.bindPose[body_].translation;
  const auto put = [&](const Bone& bone, Vector3 at, Quaternion turn) {
    bones[bone.left].translation =
        body.translation + Vector3RotateByQuaternion(at, body.rotation);
    bones[bone.left].rotation = QuaternionMultiply(body.rotation, turn);
    if (bone.right >= 0) {
      bones[bone.right].translation =
          body.translation +
          Vector3RotateByQuaternion(Mirrored(at), body.rotation);
      bones[bone.right].rotation =
          QuaternionMultiply(body.rotation, Mirrored(turn));
    }
  };
  const Quaternion twist = QuaternionFromAxisAngle(kOut, pose.twist * DEG2RAD);
  // Of the plane of the wing, from the middle of the upper arm to that of the
  // hand.
  const auto plane = [&](float along) {
    const float share = std::clamp((along - 0.5f) / 2.0f, 0.0f, 1.0f);
    return QuaternionMultiply(
        QuaternionFromAxisAngle(kAhead,
                                (pose.raise + pose.curl * share) * DEG2RAD),
        twist);
  };
  std::vector<Vector3> joints = {skeleton.bindPose[arm_[0].left].translation -
                                 from};
  for (std::size_t i = 0; i < arm_.size(); ++i) {
    const Bone& bone = arm_[i];
    const float angle = Lerp(bone.folded, bone.open, pose.open);
    const Quaternion turned =
        plane(static_cast<float>(std::min(i, lengths_.size() - 1)) + 0.5f);
    put(bone, joints[i],
        QuaternionMultiply(turned, InPlane(angle - bone.open)));
    if (i < lengths_.size()) {
      joints.push_back(
          joints[i] +
          Vector3RotateByQuaternion(
              kOut * lengths_[i], QuaternionMultiply(turned, InPlane(angle))));
    }
  }
  const float wrist = static_cast<float>(lengths_.size()) - 1.0f;
  const auto hand = std::ranges::find_if(
      feathers_, [wrist](const Bone& f) { return f.along >= wrist; });
  for (std::size_t i = 0; i < feathers_.size(); ++i) {
    const Bone& bone = feathers_[i];
    float open = bone.open;
    if (bone.along > wrist && hand != feathers_.end()) {
      open = hand->open + pose.spread * (bone.open - hand->open);
    }
    const float angle = Lerp(bone.folded, open, pose.open);
    const float share =
        static_cast<float>(i) / static_cast<float>(feathers_.size());
    const Quaternion turned = plane(bone.along);
    const auto on =
        std::min(static_cast<std::size_t>(bone.along), lengths_.size() - 1);
    const Vector3 at =
        Vector3Lerp(joints[on], joints[on + 1],
                    bone.along - static_cast<float>(on)) -
        Vector3RotateByQuaternion(kUp, turned) *
            (stack_ * static_cast<float>(i) * (1.0f - pose.open));
    const Quaternion flex =
        QuaternionFromAxisAngle(kAhead, pose.flex * share * share * DEG2RAD);
    put(bone, at,
        QuaternionMultiply(
            turned, QuaternionMultiply(QuaternionMultiply(InPlane(angle), flex),
                                       InPlane(-bone.open))));
  }
}

}  // namespace nanommo
