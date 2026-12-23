#ifndef NANOMMO_CLIENT_SCENERY_ROLLS_H_
#define NANOMMO_CLIENT_SCENERY_ROLLS_H_

#include <cmath>
#include <cstdint>

#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

/// Rolls for one numbered thing, the same for a seed on all machines.
class Rolls {
 public:
  Rolls(uint32_t seed, int thing) : seed_(Hash(seed, thing, 71)) {}

  float Between(float low, float high) {
    return std::lerp(low, high, Roll(seed_, next_++, 3));
  }
  bool Chance(float share) { return Between(0.0f, 1.0f) < share; }

 private:
  uint32_t seed_;
  int next_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROLLS_H_
