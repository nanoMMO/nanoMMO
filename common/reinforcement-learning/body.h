#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_

#include <array>
#include <span>

#include <mujoco/mujoco.h>

#include "common/reinforcement-learning/model.h"

namespace nanommo {

/// Body frame, +x forward, +y left, +z up.
struct SpiderSense {
  std::array<double, 3> velocity{};
  std::array<double, 3> spin{};
  std::array<double, 3> down{};
};

/// A spider in a MuJoCo simulation of its own.
class SpiderBody {
 public:
  /// Four MuJoCo steps of 5 ms, for control at 50 Hz.
  static constexpr int kSubsteps = 4;
  static constexpr double kControlStep = 0.02;
  /// Radians from the center of the joint's range for an action of 1.
  static constexpr double kActionScale = 0.5;
  /// Rise of the femur minus the drop of the tibia at the center pose. Meters.
  static constexpr double kStandingHeight = 0.2255 - 0.1028;
  /// Radius of the spheres at the tips of the tibias. Meters.
  static constexpr double kFootRadius = 0.008;

  SpiderBody();
  ~SpiderBody();
  SpiderBody(const SpiderBody&) = delete;
  SpiderBody& operator=(const SpiderBody&) = delete;

  /// z is the ground height, yaw is in radians from +x.
  void Reset(double x, double y, double z, double yaw);

  /// Actions are in [-1, 1].
  void Step(std::span<const float, kSpiderJoints> action);

  SpiderSense Sense() const;
  std::array<bool, 8> FeetDown() const;
  /// World frame, meters.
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
