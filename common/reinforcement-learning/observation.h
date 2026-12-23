#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_

#include <array>
#include <vector>

#include "common/reinforcement-learning/body.h"

namespace nanommo {

/// Body frame, m/s and rad/s.
struct SpiderCommand {
  double forward = 0;
  double left = 0;
  double turn = 0;
};

/// Gravity, velocity, spin, joint positions and velocities, last action,
/// command, height, sine and cosine of the phase.
inline constexpr int kSpiderObservation =
    3 + 3 + 3 + 3 * kSpiderJoints + 3 + 1 + 2;

/// Policy input, shared by training and the game to keep the two identical.
std::vector<float> Observe(const SpiderBody& body,
                           const std::array<float, kSpiderJoints>& last,
                           const SpiderCommand& command, double height,
                           double phase);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_OBSERVATION_H_
