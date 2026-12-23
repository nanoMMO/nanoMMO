#include "client/figures/legs.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"
#include "common/content/rig.h"

namespace nanommo {

namespace {

// Meters behind the ankle.
constexpr float kHeel = 0.04f;

constexpr float kToesOut = 6.0f * DEG2RAD;

// Share of its length past which a leg straightens more slowly.
constexpr float kStraight = 0.97f;

// Cosines between a leg and the direction of its knee over which the knee comes
// to turn with the leg, since no direction beside the leg is left at 1.
constexpr float kSwings = 0.6f;
constexpr float kSwung = 0.9f;

Quaternion Aim(Vector3 from, Vector3 from_front, Vector3 to, Vector3 to_front) {
  auto frame = [](Vector3 along, Vector3 front) {
    const Vector3 y = Vector3Normalize(along);
    const Vector3 z = Vector3Normalize(
        Vector3Subtract(front, Vector3Scale(y, Vector3DotProduct(front, y))));
    const Vector3 x = Vector3CrossProduct(y, z);
    return QuaternionFromMatrix(Matrix{x.x, y.x, z.x, 0.0f, x.y, y.y, z.y, 0.0f,
                                       x.z, y.z, z.z, 0.0f, 0.0f, 0.0f, 0.0f,
                                       1.0f});
  };
  return QuaternionNormalize(QuaternionMultiply(
      frame(to, to_front), QuaternionInvert(frame(from, from_front))));
}

// Direction of the knee of a leg that points along `along`.
Vector3 KneeOf(const LegBones& leg, Vector3 along, Vector3 rests,
               Quaternion yaw) {
  const Vector3 bends = Vector3RotateByQuaternion(leg.bend, yaw);
  const float lies = std::fabs(Vector3DotProduct(bends, along));
  if (lies <= kSwings) {
    return bends;
  }
  const Vector3 turned = Vector3RotateByQuaternion(
      bends,
      QuaternionFromVector3ToVector3(
          Vector3Normalize(Vector3RotateByQuaternion(rests, yaw)), along));
  return Vector3Lerp(bends, turned,
                     std::min((lies - kSwings) / (kSwung - kSwings), 1.0f));
}

Quaternion Yaw(const LegBones& leg, float yaw) {
  return QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, ToesOut(leg) + yaw);
}

}  // namespace

float ReachOf(const LegBones& leg, const Transform* bind) {
  return kStraight * (Vector3Distance(bind[leg.hip].translation,
                                      bind[leg.knee].translation) +
                      Vector3Distance(bind[leg.knee].translation,
                                      bind[leg.ankle].translation));
}

std::vector<LegBones> FindLegs(const rig::Rig& rig, const Model& model) {
  const auto bone = [&model](const std::string& name) {
    return name.empty() ? -1 : BoneNamed(model, name.c_str());
  };
  std::vector<LegBones> legs;
  for (const rig::Leg& leg : Legs(rig)) {
    const int hip = bone(leg.hip());
    const float side =
        hip >= 0 && model.skeleton.bindPose[hip].translation.x < 0.0f ? -1.0f
                                                                      : 1.0f;
    legs.push_back(
        {.hip = hip,
         .knee = bone(leg.knee()),
         .ankle = bone(leg.ankle()),
         .ball = bone(leg.ball()),
         .tip = bone(leg.tip()),
         .side = side,
         .bend = leg.has_bend()
                     ? Vector3Normalize({side * leg.bend().x(), leg.bend().y(),
                                         leg.bend().z()})
                     : Vector3{0.0f, 0.0f, leg.backward() ? -1.0f : 1.0f}});
  }
  return legs;
}

float ToesOut(const LegBones& leg) { return leg.side * kToesOut; }

Quaternion FootTurn(const LegBones& leg, float pitch, float yaw) {
  return QuaternionMultiply(Yaw(leg, yaw),
                            QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, pitch));
}

Step PlaceFoot(const LegBones& leg, const Transform* bind, Vector3 ground,
               float pitch, float yaw) {
  const Vector3 ankle = bind[leg.ankle].translation;
  const Vector3 under = {ankle.x, 0.0f, ankle.z};
  const Vector3 end = pitch > 0.0f && leg.tip >= 0
                          ? Vector3{bind[leg.tip].translation.x, 0.0f,
                                    bind[leg.tip].translation.z}
                          : Vector3{under.x, 0.0f, under.z - kHeel};
  const Vector3 touch = Vector3Add(
      ground,
      Vector3RotateByQuaternion(Vector3Subtract(end, under), Yaw(leg, yaw)));
  return {.ankle = Vector3Add(
              touch, Vector3RotateByQuaternion(Vector3Subtract(ankle, end),
                                               FootTurn(leg, pitch, yaw))),
          .pitch = pitch,
          .yaw = yaw};
}

void ReachFoot(const LegBones& leg, const Transform* bind, const Step& step,
               Transform* pose) {
  ReachFoot(leg, bind, step, FootTurn(leg, step.pitch, step.yaw), pose);
}

void ReachFoot(const LegBones& leg, const Transform* bind, const Step& step,
               Quaternion foot, Transform* pose) {
  const Vector3 rest_ankle = bind[leg.ankle].translation;
  const Quaternion yaw = Yaw(leg, step.yaw);
  const Vector3 ankle = step.ankle;
  const Vector3 hip = pose[leg.hip].translation;
  const Vector3 rest_hip = bind[leg.hip].translation;
  const Vector3 rest_knee = bind[leg.knee].translation;
  const float thigh = Vector3Distance(rest_hip, rest_knee);
  const float shin = Vector3Distance(rest_knee, rest_ankle);
  const Vector3 front = Vector3RotateByQuaternion({0.0f, 0.0f, 1.0f}, yaw);
  const Vector3 gap = Vector3Subtract(ankle, hip);
  const float length = thigh + shin;
  const float soft = kStraight * length;
  float reach = std::max(Vector3Length(gap), std::fabs(thigh - shin));
  if (reach > soft) {
    const float rest = length - soft;
    reach = soft + rest * (1.0f - std::exp(-(reach - soft) / rest));
  }
  const Vector3 along = Vector3Normalize(gap);
  const Vector3 bends =
      KneeOf(leg, along, Vector3Subtract(rest_ankle, rest_hip), yaw);
  const Vector3 out = Vector3Normalize(Vector3Subtract(
      bends, Vector3Scale(along, Vector3DotProduct(bends, along))));
  const float cosine =
      (thigh * thigh + reach * reach - shin * shin) / (2.0f * thigh * reach);
  const float sine = std::sqrt(std::max(0.0f, 1.0f - cosine * cosine));
  const Vector3 knee =
      Vector3Add(hip, Vector3Add(Vector3Scale(along, thigh * cosine),
                                 Vector3Scale(out, thigh * sine)));
  const Vector3 placed = Vector3Add(hip, Vector3Scale(along, reach));

  const Vector3 ahead{0.0f, 0.0f, 1.0f};
  pose[leg.hip].rotation = Aim(Vector3Subtract(rest_knee, rest_hip), ahead,
                               Vector3Subtract(knee, hip), front);
  pose[leg.knee] = {
      .translation = knee,
      .rotation = Aim(Vector3Subtract(rest_ankle, rest_knee), ahead,
                      Vector3Subtract(placed, knee), front),
      .scale = {1.0f, 1.0f, 1.0f}};
  pose[leg.ankle] = {
      .translation = placed, .rotation = foot, .scale = {1.0f, 1.0f, 1.0f}};
  if (leg.ball >= 0) {
    pose[leg.ball] = {
        .translation = Vector3Add(
            placed,
            Vector3RotateByQuaternion(
                Vector3Subtract(bind[leg.ball].translation, rest_ankle), foot)),
        .rotation = foot,
        .scale = {1.0f, 1.0f, 1.0f}};
  }
  if (leg.ball >= 0 && leg.tip >= 0) {
    pose[leg.tip] = {.translation = Vector3Add(
                         pose[leg.ball].translation,
                         Vector3RotateByQuaternion(
                             Vector3Subtract(bind[leg.tip].translation,
                                             bind[leg.ball].translation),
                             foot)),
                     .rotation = foot,
                     .scale = {1.0f, 1.0f, 1.0f}};
  }
}

}  // namespace nanommo
