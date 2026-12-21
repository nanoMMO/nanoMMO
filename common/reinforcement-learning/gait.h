#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_

#include <array>

#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// An alternating tetrapod, as most spiders walk.
inline constexpr double kGaitHz = 2.0;
inline constexpr std::array<int, 4> kGaitFirst = {0, 5, 2, 7};
inline constexpr std::array<int, 4> kGaitSecond = {4, 1, 6, 3};
/// In meters, at the middle of the swing.
inline constexpr double kGaitSwingHeight = 0.035;

bool Moving(const SpiderCommand& command);

/// The feet's heights over the ground at this phase.
std::array<double, 8> PlannedHeights(double phase, bool moving);

std::array<bool, 8> PlannedDown(double phase, bool moving);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_
