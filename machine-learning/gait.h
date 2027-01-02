#ifndef NANOMMO_MACHINE_LEARNING_GAIT_H_
#define NANOMMO_MACHINE_LEARNING_GAIT_H_

#include "machine-learning/creature.h"

namespace nanommo {

bool Moving(const WalkCommand& command);

/// Where the gait wants a foot.
struct PlannedFoot {
  bool down = true;
  /// Above the ground, meters.
  double height = 0;
  /// Of the place under the body, in lengths of a step, from -0.5 to 0.5.
  double ahead = 0;
};

/// `phase` is in [0, 1). The feet of a creature that isn't moving stay down.
PlannedFoot Planned(const Creature& creature, int leg, double phase,
                    bool moving);

}  // namespace nanommo

#endif  // NANOMMO_MACHINE_LEARNING_GAIT_H_
