#ifndef NANOMMO_CLIENT_FIGURES_LEGS_H_
#define NANOMMO_CLIENT_FIGURES_LEGS_H_

#include <vector>

#include <raylib.h>

#include "common/content/rig.pb.h"

namespace nanommo {

/// Bones of a leg, or -1 for a joint the leg doesn't have.
struct LegBones {
  int hip = -1;
  int knee = -1;
  int ankle = -1;
  int ball = -1;
  int tip = -1;
  /// 1 on the left and -1 on the right.
  float side = 1.0f;
  /// Direction of the knee in the figure's frame, for a foot that points ahead.
  Vector3 bend{0.0f, 0.0f, 1.0f};
};

/// Same order as Legs().
std::vector<LegBones> FindLegs(const rig::Rig& rig, const Model& model);

struct Step {
  Vector3 ankle{0.0f, 0.0f, 0.0f};
  /// Radians. The yaw is relative to a standing foot.
  float pitch = 0.0f;
  float yaw = 0.0f;
};

/// Radians. A standing foot points a little outward.
float ToesOut(const LegBones& leg);

/// Rotation of a foot relative to the bind pose.
Quaternion FootTurn(const LegBones& leg, float pitch, float yaw);

/// `ground` is the point below the ankle of a flat foot. The foot pitches
/// about the tip of its toes, or about the heel for a negative pitch.
Step PlaceFoot(const LegBones& leg, const Transform* bind, Vector3 ground,
               float pitch, float yaw = 0.0f);

/// Meters from the hip to the ankle, up to which ReachFoot() is exact.
float ReachOf(const LegBones& leg, const Transform* bind);

/// Two-bone inverse kinematics. Moves the bones below the hip.
void ReachFoot(const LegBones& leg, const Transform* bind, const Step& step,
               Transform* pose);

/// As above, with a separate rotation of the foot. The knee follows step.yaw.
void ReachFoot(const LegBones& leg, const Transform* bind, const Step& step,
               Quaternion foot, Transform* pose);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_LEGS_H_
