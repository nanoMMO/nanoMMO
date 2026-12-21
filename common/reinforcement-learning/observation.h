#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_

#include <array>
#include <vector>

#include "common/reinforcement-learning/body.h"

namespace nanommo {

/// In the spider's frame, in meters and radians a second.
struct SpiderCommand {
  double forward = 0;
  double left = 0;
  double turn = 0;
};

/// Down, velocity, spin, joints, last action, command, height and phase.
inline constexpr int kSpiderObservation =
    3 + 3 + 3 + 3 * kSpiderJoints + 3 + 1 + 2;

/// Training and the game both use this, for a policy to see the same numbers.
std::vector<float> Observe(const SpiderBody& body,
                           const std::array<float, kSpiderJoints>& last,
                           const SpiderCommand& command, double height,
                           double phase);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
