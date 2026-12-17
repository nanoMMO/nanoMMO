#include "common/reinforcement-learning/observation.h"

#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace nanommo {

std::vector<float> Observe(const SpiderBody& body,
                           const std::array<float, kSpiderJoints>& last,
                           const SpiderCommand& command, double height,
                           double phase) {
  const SpiderSense sense = body.Sense();
  const mjData& d = body.data();
  std::vector<float> o;
  o.reserve(kSpiderObservation);
  for (double x : sense.down) o.push_back(static_cast<float>(x));
  for (double x : sense.velocity) o.push_back(static_cast<float>(x));
  // Each is scaled to be about one at its usual largest, which the network
  // learns faster from.
  for (double x : sense.spin) o.push_back(static_cast<float>(x * 0.25));
  for (int i = 0; i < kSpiderJoints; i++) {
    o.push_back(static_cast<float>(d.qpos[7 + i]));
  }
  for (int i = 0; i < kSpiderJoints; i++) {
    o.push_back(static_cast<float>(d.qvel[6 + i] * 0.05));
  }
  for (float x : last) o.push_back(x);
  o.push_back(static_cast<float>(command.forward * 2));
  o.push_back(static_cast<float>(command.left * 2));
  o.push_back(static_cast<float>(command.turn));
  o.push_back(static_cast<float>(height * 5));
  o.push_back(static_cast<float>(std::sin(2 * std::numbers::pi * phase)));
  o.push_back(static_cast<float>(std::cos(2 * std::numbers::pi * phase)));
  return o;
}

}  // namespace nanommo
