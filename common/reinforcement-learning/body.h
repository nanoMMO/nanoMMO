#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_

#include <array>
#include <span>

#include <mujoco/mujoco.h>

#include "common/reinforcement-learning/model.h"

namespace nanommo {

/// In the body's own frame, with x forward, y to its left and z up.
struct SpiderSense {
  std::array<double, 3> velocity{};
  std::array<double, 3> spin{};
  std::array<double, 3> down{};
};

/// A spider in a MuJoCo world of its own.
class SpiderBody {
 public:
  /// Four of MuJoCo's steps of 5 ms, 50 a second.
  static constexpr int kSubsteps = 4;
  static constexpr double kControlStep = 0.02;
  /// In radians from the joint's middle, for an action of 1.
  static constexpr double kActionScale = 0.5;
  /// The femur's rise less the tibia's fall, with the joints in the middle.
  static constexpr double kStandingHeight = 0.2255 - 0.1028;
  /// The feet are spheres at the tips of the tibias.
  static constexpr double kFootRadius = 0.008;

  SpiderBody();
  ~SpiderBody();
  SpiderBody(const SpiderBody&) = delete;
  SpiderBody& operator=(const SpiderBody&) = delete;

  /// Yaw is in radians from the x axis, and z is the ground's height.
  void Reset(double x, double y, double z, double yaw);

  /// Actions are from -1 to 1.
  void Step(std::span<const float, kSpiderJoints> action);

  SpiderSense Sense() const;
  std::array<bool, 8> FeetDown() const;
  /// In the world's frame.
  std::array<std::array<double, 3>, 8> Feet() const;

  const mjModel& model() const { return *model_; }
  mjModel& model() { return *model_; }
  const mjData& data() const { return *data_; }
  mjData& data() { return *data_; }

 private:
  mjModel* model_ = nullptr;
  mjData* data_ = nullptr;
  std::array<int, 8> feet_{};
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_
