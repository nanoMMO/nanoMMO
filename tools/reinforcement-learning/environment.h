#ifndef NANOMMO_TOOLS_REINFORCEMENT_LEARNING_ENVIRONMENT_H_
#define NANOMMO_TOOLS_REINFORCEMENT_LEARNING_ENVIRONMENT_H_

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "hne/core/environment.hpp"

#include "common/reinforcement-learning/body.h"
#include "common/reinforcement-learning/observation.h"

namespace nanommo {

/// The spider as HNE trains it: a command to follow, changed every four
/// seconds, on a ground that's bumpy half the time, for 20 seconds or until
/// it falls over.
class SpiderEnvironment : public hne::IEnvironment {
 public:
  /// How often the ground is bumpy, and how high its bumps go at most.
  explicit SpiderEnvironment(uint32_t seed, double rough = 0.5,
                             double bumps = 0.04);

  hne::SpaceSpec observation_space() const override;
  hne::SpaceSpec action_space() const override;
  std::string name() const override { return "spider"; }
  hne::Tensor reset(int32_t seed = -1) override;
  hne::StepResult step(const hne::Action& action) override;

  /// Holds the command at this one, for the walk tool's measurements.
  void Hold(const SpiderCommand& command) { held_ = command; }
  /// Makes each ground this many metres from its lowest to its highest.
  void HoldGround(double height) { held_ground_ = height; }
  const SpiderBody& body() const { return body_; }
  /// The height of the ground at x, y.
  double Ground(double x, double y) const;

 private:
  double Uniform(double lo, double hi);
  SpiderCommand NewCommand();
  void MakeGround(double height);
  hne::Tensor Seen() const;

  SpiderBody body_;
  std::mt19937 random_;
  double rough_;
  double bumps_;
  std::vector<double> ground_;
  double ground_height_ = 0;
  SpiderCommand command_;
  std::optional<SpiderCommand> held_;
  std::optional<double> held_ground_;
  std::array<float, kSpiderJoints> last_{};
  std::array<std::array<double, 3>, 8> feet_{};
  double phase_ = 0;
  int steps_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_REINFORCEMENT_LEARNING_ENVIRONMENT_H_
