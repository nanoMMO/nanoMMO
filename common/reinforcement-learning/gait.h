#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_

#include <array>

#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// An alternating tetrapod, as most spiders walk. L1, R2, L3 and R4 swing
/// while the other four hold the body up, then they trade, twice a second,
/// with all eight down for a moment between the halves.
inline constexpr double kGaitHz = 2.0;
inline constexpr std::array<int, 4> kGaitFirst = {0, 5, 2, 7};
inline constexpr std::array<int, 4> kGaitSecond = {4, 1, 6, 3};
/// How high a swinging foot goes, at the middle of its swing.
inline constexpr double kGaitSwingHeight = 0.035;

/// Whether the command asks the spider to move at all. Standing still, all
/// its feet stay down.
bool Moving(const SpiderCommand& command);

/// How high above the ground each foot should be at this phase: none while
/// it holds the body up, an arc up and down again while it swings.
std::array<double, 8> PlannedHeights(double phase, bool moving);

/// Which feet should be down at this phase.
std::array<bool, 8> PlannedDown(double phase, bool moving);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_GAIT_H_
