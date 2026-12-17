#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_

#include <array>
#include <vector>

#include "common/reinforcement-learning/body.h"

namespace nanommo {

/// What the spider is asked to do, in its own frame: metres a second forward
/// and to its left, and radians a second to turn left.
struct SpiderCommand {
  double forward = 0;
  double left = 0;
  double turn = 0;
};

/// The policy sees the way down, how fast the body moves and turns, each
/// joint's angle and speed, its last action, the command, its height, and
/// the gait's clock as the sine and cosine of its phase.
inline constexpr int kSpiderObservation =
    3 + 3 + 3 + 3 * kSpiderJoints + 3 + 1 + 2;

/// The observation, with the body `height` metres above the ground under it
/// and the gait's clock at `phase`. Training and the game both build it
/// here, so a policy sees the same numbers in both.
std::vector<float> Observe(const SpiderBody& body,
                           const std::array<float, kSpiderJoints>& last,
                           const SpiderCommand& command, double height,
                           double phase);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
