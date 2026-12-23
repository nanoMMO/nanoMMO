#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_

#include <array>
#include <string>

#include "hne/core/policy_net.hpp"

#include "common/reinforcement-learning/body.h"
#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// Runs a trained policy on a simulated spider, 50 times a second.
///
/// ```
///   SpiderCommand --> Observe() --> PolicyNet --> SpiderBody::Step()
///                        ^                            | 4 steps of 5 ms
///                        +---- SpiderSense, joints ---+
/// ```
class SpiderWalker {
 public:
  /// policy_json is HNE's JSON export.
  explicit SpiderWalker(const std::string& policy_json);
  /// Copies of one policy can drive many spiders.
  explicit SpiderWalker(hne::PolicyNet policy);

  void Reset(double x, double y, double yaw);
  void Step(const SpiderCommand& command);
  /// Moves it back to the center of the ground plane without changing its pose.
  void Recentre();

  const SpiderBody& body() const { return body_; }

 private:
  SpiderBody body_;
  hne::PolicyNet policy_;
  std::array<float, kSpiderJoints> last_{};
  double phase_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_
