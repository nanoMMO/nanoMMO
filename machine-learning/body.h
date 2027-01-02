#ifndef NANOMMO_MACHINE_LEARNING_BODY_H_
#define NANOMMO_MACHINE_LEARNING_BODY_H_

#include <array>
#include <span>

#include <mujoco/mujoco.h>
#include "absl/container/inlined_vector.h"
#include "machine-learning/creature.h"

namespace nanommo {

template <typename T>
using PerLeg = absl::InlinedVector<T, 8>;

/// Body frame, +x forward, +y left, +z up.
struct BodySense {
  std::array<double, 3> velocity{};
  std::array<double, 3> spin{};
  std::array<double, 3> down{};
};

/// A creature in a separate MuJoCo simulation.
class CreatureBody {
 public:
  /// Four MuJoCo steps of 5 ms, for control at 50 Hz.
  static constexpr int kSubsteps = 4;
  static constexpr double kControlStep = 0.02;
  /// Radians from the center of the joint's range for an action of 1.
  static constexpr double kActionScale = 0.5;

  /// The creature has to outlive the body.
  explicit CreatureBody(const Creature& creature);
  ~CreatureBody();
  CreatureBody(const CreatureBody&) = delete;
  CreatureBody& operator=(const CreatureBody&) = delete;

  /// z is the ground height, yaw is in radians from +x.
  void Reset(double x, double y, double z, double yaw);

  /// Actions are in [-1, 1], one per joint.
  void Step(std::span<const float> action);

  BodySense Sense() const;
  PerLeg<bool> FeetDown() const;
  /// World frame, meters.
  PerLeg<std::array<double, 3>> Feet() const;
  /// On a side or on the ground, at `height` meters above it.
  bool Fallen(double height) const;

  const Creature& creature() const { return creature_; }
  const mjModel& model() const { return *model_; }
  mjModel& model() { return *model_; }
  const mjData& data() const { return *data_; }
  mjData& data() { return *data_; }

 private:
  const Creature& creature_;
  mjModel* model_ = nullptr;
  mjData* data_ = nullptr;
  PerLeg<int> feet_;
};

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_BODY_H_
