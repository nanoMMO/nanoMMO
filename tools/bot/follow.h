#ifndef NANOMMO_TOOLS_BOT_FOLLOW_H_
#define NANOMMO_TOOLS_BOT_FOLLOW_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Sunflower spiral, golden angle between places. The hundredth is 15 m out.
Place FollowPlace(uint32_t number, float x, float z);

struct KeepingUp {
  bool moving = false;
  bool running = false;
  /// m/s.
  float x = 0.0f;
  float z = 0.0f;
};

/// The gate that a player last seen at (x, z) of a land went through, or
/// nullptr. Leaves out dungeons, which each player has a copy of.
const Gate* GateTaken(int land, float x, float z);

/// State after walk_to, which arrives at running speed.
KeepingUp AtARun(Place place, float x, float z);

/// Movement keys toward the place, with eased speed and direction. Call once
/// per tick.
protocol::Input KeepUp(KeepingUp& state, Place place, float x, float z,
                       bool they_run);

/// Finds the monster that the followed player is fighting.
class Assist {
 public:
  using Clock = std::chrono::steady_clock;

  void Hit(uint32_t monster, Clock::time_point now);

  void Hurt(Clock::time_point now);

  /// Monster id, or 0.
  uint32_t Foe(const protocol::Player& them,
               const std::map<uint32_t, protocol::Monster>& monsters,
               Clock::time_point now);

 private:
  uint32_t monster_ = 0;
  Clock::time_point fought_;
  std::optional<Clock::time_point> hurt_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_FOLLOW_H_
