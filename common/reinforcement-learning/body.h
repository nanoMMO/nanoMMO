#ifndef NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_
#define NANOMMO_COMMON_REINFORCEMENT_LEARNING_BODY_H_

#include <array>
#include <span>

#include <mujoco/mujoco.h>

#include "common/reinforcement-learning/model.h"

namespace nanommo {

/// What the spider's body feels, in its own frame (x forward, y to its left,
/// z up): how fast it moves, how fast it turns, and which way is down.
struct SpiderSense {
  std::array<double, 3> velocity{};
  std::array<double, 3> spin{};
  std::array<double, 3> down{};
};

/// A spider in a world of its own, simulated by MuJoCo. Its owner moves it a
/// control step at a time, giving each joint the angle to pull towards.
class SpiderBody {
 public:
  /// A control step is four of MuJoCo's steps of 5 ms, 50 a second.
  static constexpr int kSubsteps = 4;
  static constexpr double kControlStep = 0.02;
  /// An action of 1 asks for this many radians from the joint's middle.
  static constexpr double kActionScale = 0.5;
  /// How high the body stands above its feet with each joint in the middle
  /// of its range, from the femur's rise and the tibia's fall.
  static constexpr double kStandingHeight = 0.2255 - 0.1028;
  /// The feet are spheres of this radius at the tips of the tibias.
  static constexpr double kFootRadius = 0.008;

  SpiderBody();
  ~SpiderBody();
  SpiderBody(const SpiderBody&) = delete;
  SpiderBody& operator=(const SpiderBody&) = delete;

  /// Puts the spider at x, y facing yaw (radians from the x axis), its
  /// joints in the middle, its feet a few centimetres above the ground at
  /// height z.
  void Reset(double x, double y, double z, double yaw);

  /// Pulls each joint towards its action, from -1 to 1, then steps the world
  /// on by a control step.
  void Step(std::span<const float, kSpiderJoints> action);

  SpiderSense Sense() const;
  /// Whether each foot presses on the ground, from its touch sensor.
  std::array<bool, 8> FeetDown() const;
  /// Where each foot is, in the world.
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
