#ifndef NANOMMO_MACHINE_LEARNING_WALKER_H_
#define NANOMMO_MACHINE_LEARNING_WALKER_H_

#include <vector>

#include "machine-learning/body.h"
#include "machine-learning/policy.h"

namespace nanommo {

/// Runs a trained policy on a simulated creature, 50 times a second.
///
/// ```
///   WalkCommand --> Observe() --> PolicyNet --> CreatureBody::Step()
///                      ^                            | 4 steps of 5 ms
///                      +---- BodySense, joints -----+
/// ```
class CreatureWalker {
 public:
  /// Copies of one policy can drive many creatures.
  explicit CreatureWalker(Policy policy);

  void Reset(double x, double y, double yaw);
  void Step(const WalkCommand& command);
  /// Moves it back to the center of the ground plane without changing the pose.
  void Recentre();

  const CreatureBody& body() const { return body_; }

 private:
  CreatureBody body_;
  hne::PolicyNet net_;
  std::vector<float> last_;
  double phase_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_WALKER_H_
