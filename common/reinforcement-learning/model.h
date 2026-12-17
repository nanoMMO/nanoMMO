#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_

#include <array>
#include <string>
#include <string_view>

namespace nanommo {

/// The spider's legs, in the order of their joints, actuators and touch
/// sensors, the left side from the front, then the right.
inline constexpr std::array<std::string_view, 8> kSpiderLegs = {
    "L1", "L2", "L3", "L4", "R1", "R2", "R3", "R4"};

/// Three joints a leg, a hip that swings it forward and back, a femur that
/// lifts it and a knee that bends it.
inline constexpr int kSpiderJoints = 3 * kSpiderLegs.size();

/// The ground is a height field this many samples a side, over a square
/// kSpiderGroundSize metres from the middle to each edge. It's flat until
/// something writes heights into it.
inline constexpr int kSpiderGroundSamples = 160;
inline constexpr double kSpiderGroundSize = 8.0;

/// The spider as MuJoCo's XML, in metres and kilograms. Its body is two
/// ellipsoids, and its legs hang from the front one, with a position actuator
/// on each joint and a touch sensor on each foot.
std::string SpiderXml();

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
