#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_WALKER_H_

#include <array>
#include <string>

#include "hne/core/policy_net.hpp"

#include "common/reinforcement-learning/body.h"
#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// A spider that walks where it's told, on a flat ground: its body in MuJoCo,
/// and a trained policy choosing each joint's action, 50 times a second.
class SpiderWalker {
 public:
  /// The policy from HNE's JSON export, which must take the observation and
  /// give an action for each joint.
  explicit SpiderWalker(const std::string& policy_json);
  /// A policy read already, which many spiders can share.
  explicit SpiderWalker(hne::PolicyNet policy);

  void Reset(double x, double y, double yaw);
  /// Asks the policy what to do about the command, and does it for a
  /// control step.
  void Step(const SpiderCommand& command);
  /// Moves the spider back over the middle of its ground, with its heading,
  /// height and speeds as they were. The ground is flat, which means the
  /// spider feels nothing of the move.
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
