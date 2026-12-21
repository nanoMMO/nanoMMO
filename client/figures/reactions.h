#ifndef NANOMMO_CLIENT_FIGURES_REACTIONS_H_
#define NANOMMO_CLIENT_FIGURES_REACTIONS_H_

#include <cstdint>
#include <map>
#include <vector>

#include "client/figures/animator.h"

namespace nanommo {

/// How monsters take blows, with a flash, a rock back and a tumble.
class Reactions {
 public:
  /// In seconds.
  static constexpr float kFlashTime = 0.15f;
  /// In radians at most, and in seconds to get there and back.
  static constexpr float kRock = 0.3f;
  static constexpr float kRockIn = 0.03f;
  static constexpr float kRockOut = 0.12f;
  /// In radians for each meter up.
  static constexpr float kTumble = 0.6f;
  /// In seconds, long enough for a monster thrown up to come down.
  static constexpr float kHeld = 2.0f;

  void Hit(uint32_t monster, uint32_t player);

  void Update(float seconds);

  void Apply(std::vector<Figure>& figures);

 private:
  struct Blow {
    uint32_t player = 0;
    float age = 0.0f;
    float away = 0.0f;
    bool aimed = false;
  };
  std::map<uint32_t, Blow> blows_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_REACTIONS_H_
