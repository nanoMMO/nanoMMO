#ifndef NANOMMO_CLIENT_FIGURES_HELD_POSES_H_
#define NANOMMO_CLIENT_FIGURES_HELD_POSES_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/slings.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Rate of the poses, "on twos" in drawn animation.
inline constexpr float kPosesASecond = 12.0f;

/// Limited animation. A figure keeps a pose for several frames, while the
/// position and yaw change on each one.
///
///   frame     0   1   2   3   4   5   6   7
///   position  0   1   2   3   4   5   6   7
///   pose      0   0   0   0   0   5   5   5    12 a second at 60 fps
///
/// A new motion, a new cast, a spot, a dash and a landed hit start a new pose
/// at once.
class HeldPoses {
 public:
  /// Gives both a new pose in the next Apply.
  void Hit(uint32_t monster, uint32_t player);
  void HitRival(uint32_t rival, uint32_t player);
  void Hurt(uint32_t player);

  void Apply(std::vector<Figure>& figures, float seconds);

 private:
  /// The fields of Figure that a pose depends on.
  using Pose = std::tuple<protocol::Motion, uint32_t, float, protocol::Motion,
                          uint32_t, float, float, std::array<Stow, 2>, float,
                          float, float, float, float, std::optional<Vector3>,
                          Leap, float, float, Rush, float>;

  struct Held {
    Pose pose;
    uint32_t casts = 0;
    uint32_t emote = 0;
    uint32_t stance = 0;
    bool riding = false;
    int spot = 0;
    /// Seconds until the next pose.
    float left = 0.0f;
    bool seen = false;
  };

  std::map<uint64_t, Held> held_;
  std::vector<uint32_t> monsters_hit_;
  std::vector<uint32_t> players_hit_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HELD_POSES_H_
