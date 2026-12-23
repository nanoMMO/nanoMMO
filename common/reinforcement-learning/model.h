#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_

#include <array>
#include <string>
#include <string_view>

namespace nanommo {

/// Order of the joints, the actuators and the touch sensors.
inline constexpr std::array<std::string_view, 8> kSpiderLegs = {
    "L1", "L2", "L3", "L4", "R1", "R2", "R3", "R4"};

/// Hip, femur and knee per leg.
inline constexpr int kSpiderJoints = 3 * kSpiderLegs.size();

/// Samples per side of the height field, and its half extent in meters.
inline constexpr int kSpiderGroundSamples = 160;
inline constexpr double kSpiderGroundSize = 8.0;

/// MuJoCo XML of the spider, in meters and kilograms.
std::string SpiderXml();

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_MODEL_H_
