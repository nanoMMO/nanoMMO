#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_

#include <array>
#include <string>

#include "hne/core/policy_net.hpp"

#include "common/reinforcement-learning/body.h"
#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// A spider in MuJoCo whose trained policy walks it on flat ground.
class SpiderWalker {
 public:
  /// From HNE's JSON export.
  explicit SpiderWalker(const std::string& policy_json);
  /// Many spiders can share one policy.
  explicit SpiderWalker(hne::PolicyNet policy);

  void Reset(double x, double y, double yaw);
  void Step(const SpiderCommand& command);
  /// Back over the middle of its ground, which it can't feel on flat ground.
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
