#ifndef NANOMMO_CLIENT_SCENERY_TOWER_MAGIC_H_
#define NANOMMO_CLIENT_SCENERY_TOWER_MAGIC_H_

#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/knots.h"

namespace nanommo {

/// The magic of the towers of Campus Martius: a vortex over each one, and the
/// ball of energy it throws at a player.
///
/// ```
///  into the swing   0 --------- kGathers --------- hit ------- + kBursts
///  ball             | grows in the vortex | flies at the player | bursts |
/// ```
class TowerMagic {
 public:
  /// Seconds.
  static constexpr float kGathers = 0.45f;
  static constexpr float kBursts = 0.3f;

  /// Calls `burst` with where a ball has just landed, and its color.
  void Update(const std::vector<Figure>& figures, float seconds,
              const std::function<void(Vector3, Color)>& burst = {});

  void Clear() { towers_.clear(); }

  /// Frames per second of the strands, 0 for each frame.
  void set_rate(float rate) { rate_ = rate; }

  /// The vortices and the balls, to draw with Knots::Draw().
  const std::vector<Knot>& knots() const { return knots_; }

 private:
  struct Tower {
    float phase = 0.0f;
    float anger = 0.0f;
    /// From 0 for a fallen tower to 1.
    float stands = 0.0f;
    /// Seconds into the swing in the last frame.
    float into = 0.0f;
    bool seen = false;
  };

  /// The ball on its way to `aim`, whose height is from the tower's foot.
  void Throw(const Figure& figure, Vector3 aim, Tower& tower,
             const std::function<void(Vector3, Color)>& burst);
  float Held(float phase) const;

  std::map<uint32_t, Tower> towers_;
  std::vector<Knot> knots_;
  float rate_ = 0.0f;
};

/// Middle of the vortex over a tower with its foot at `foot`.
Vector3 VortexOver(Vector3 foot);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TOWER_MAGIC_H_
