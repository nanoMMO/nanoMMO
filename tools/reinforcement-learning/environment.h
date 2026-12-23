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

/// Training environment. Episodes last 20 s or until the spider falls.
class SpiderEnvironment : public hne::IEnvironment {
 public:
  /// rough is the fraction of episodes on bumpy ground, bumps the maximum
  /// height in meters.
  explicit SpiderEnvironment(uint32_t seed, double rough = 0.5,
                             double bumps = 0.04);

  hne::SpaceSpec observation_space() const override;
  hne::SpaceSpec action_space() const override;
  std::string name() const override { return "spider"; }
  hne::Tensor reset(int32_t seed = -1) override;
  hne::StepResult step(const hne::Action& action) override;

  /// Fixed command, for nanommo_rl_walk.
  void Hold(const SpiderCommand& command) { held_ = command; }
  /// Meters from the lowest to the highest point.
  void HoldGround(double height) { held_ground_ = height; }
  const SpiderBody& body() const { return body_; }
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
