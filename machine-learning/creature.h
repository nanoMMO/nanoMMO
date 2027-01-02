#ifndef NANOMMO_MACHINE_LEARNING_CREATURE_H_
#define NANOMMO_MACHINE_LEARNING_CREATURE_H_

#include <string>
#include <string_view>
#include <vector>

namespace nanommo {

/// Body frame, m/s and rad/s.
struct WalkCommand {
  double forward = 0;
  double left = 0;
  double turn = 0;
};

/// Samples per side of the height field, and the half extent in meters.
inline constexpr int kGroundSamples = 160;
inline constexpr double kGroundSize = 8.0;

struct CreatureLeg {
  /// The site at the foot is <name>_tip in the model.
  std::string name;
  /// Phase of the gait at which the foot lifts, in [0, 1).
  double lifts = 0;
};

/// A body that learns to walk, with what the gait and the reward depend on.
/// Meters, kilograms, seconds, newton meters.
struct Creature {
  /// As in the policy files and the arguments of the tools.
  std::string name;
  /// MuJoCo XML. The body is the first body, the joints, the actuators and the
  /// touch sensors follow the order of the legs.
  std::string xml;
  std::vector<CreatureLeg> legs;
  int joints_per_leg = 3;

  /// Of the body's origin above the ground, with all joints at 0.
  double standing_height = 0;
  /// Below this it counts as crouching, and below `fallen_height` as fallen.
  double low_height = 0;
  double fallen_height = 0;
  double foot_radius = 0;
  /// Limit of the actuators.
  double strength = 0;

  double gait_hz = 2;
  /// Share of the cycle that a foot is in the air.
  double swing = 0.45;
  /// Peak height of a foot in the swing phase.
  double swing_height = 0;

  /// Bounds of the commands in training.
  WalkCommand fastest;
  double fastest_back = 0;
  /// Commands of the keys, the measurements and the wall.
  WalkCommand easy;
  double easy_back = 0;
  WalkCommand arc;
  /// Squared error of the speed that lowers the reward to 1/e.
  double speed_tolerance = 0;
  /// Most that a step earns for following the turn. The speed earns up to 2.
  double turn_weight = 1;

  /// Of the camera, compared to the spider's, and the height it looks at.
  double view_distance = 1;
  double view_height = 0;

  int joints() const { return joints_per_leg * static_cast<int>(legs.size()); }
};

const Creature& Spider();
const Creature& BoneHound();
const Creature& Skeleton();

/// Null for a name that none has.
const Creature* FindCreature(std::string_view name);

/// The parts of a model that all creatures share.
struct ModelParts {
  std::string_view name;
  /// Attributes of the joints' defaults.
  std::string_view joints;
  /// Attributes of the position actuators.
  std::string_view actuators;
  /// Names of the joints of a leg, after the name of the leg.
  std::vector<std::string_view> leg_joints;
  /// Inside <worldbody>.
  std::string body;
};

/// Adds the ground, a position actuator per joint and a touch sensor per foot.
std::string ModelXml(const ModelParts& parts,
                     const std::vector<CreatureLeg>& legs);

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_CREATURE_H_
