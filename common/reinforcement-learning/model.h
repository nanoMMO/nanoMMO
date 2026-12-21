#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_

#include <array>
#include <string>
#include <string_view>

namespace nanommo {

/// In the order of the joints, the actuators and the touch sensors.
inline constexpr std::array<std::string_view, 8> kSpiderLegs = {
    "L1", "L2", "L3", "L4", "R1", "R2", "R3", "R4"};

/// A hip, a femur and a knee per leg.
inline constexpr int kSpiderJoints = 3 * kSpiderLegs.size();

/// Samples a side of the height field, and meters from its middle to an edge.
inline constexpr int kSpiderGroundSamples = 160;
inline constexpr double kSpiderGroundSize = 8.0;

/// The spider as MuJoCo's XML, in meters and kilograms.
std::string SpiderXml();

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
