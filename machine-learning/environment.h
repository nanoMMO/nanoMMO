#ifndef NANOMMO_MACHINE_LEARNING_ENVIRONMENT_H_
#define NANOMMO_MACHINE_LEARNING_ENVIRONMENT_H_

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "hne/core/environment.hpp"
#include "machine-learning/body.h"
#include "machine-learning/creature.h"

namespace nanommo {

/// Training environment. Episodes last 20 s, or until the creature falls or
/// comes to the edge of the ground.
class CreatureEnvironment : public hne::IEnvironment {
 public:
  /// The creature has to outlive the environment.
  CreatureEnvironment(const Creature& creature, uint32_t seed);

  hne::SpaceSpec observation_space() const override;
  hne::SpaceSpec action_space() const override;
  std::string name() const override { return creature_.name; }
  /// Goes on with the random numbers for a negative seed.
  hne::Tensor reset(int32_t seed) override;
  hne::StepResult step(const hne::Action& action) override;

  /// Fixed command, for nanommo_rl_walk.
  void Hold(const WalkCommand& command) { held_ = command; }
  /// Meters from the lowest to the highest point.
  void HoldGround(double height) { held_ground_ = height; }
  const CreatureBody& body() const { return body_; }
  double Ground(double x, double y) const;

 private:
  double Uniform(double lo, double hi);
  WalkCommand NewCommand();
  void MakeGround(double height);
  /// Meters along the ground between the foot and the spot that the gait
  /// wants, `ahead` steps in front of the foot's place under the body.
  double Misplaced(int leg, const std::array<double, 3>& foot,
                   double ahead) const;
  hne::Tensor Seen() const;

  const Creature& creature_;
  CreatureBody body_;
  std::mt19937 random_;
  std::vector<double> ground_;
  double ground_height_ = 0;
  WalkCommand command_;
  std::optional<WalkCommand> held_;
  std::optional<double> held_ground_;
  std::vector<float> last_;
  PerLeg<std::array<double, 3>> feet_;
  /// Of the feet from the body, forward and left, with all joints at 0.
  PerLeg<std::array<double, 2>> places_;
  double phase_ = 0;
  int steps_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_ENVIRONMENT_H_
