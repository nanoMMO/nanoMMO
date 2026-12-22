#ifndef NANOMMO_TOOLS_BOT_FOLLOW_H_
#define NANOMMO_TOOLS_BOT_FOLLOW_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A golden angle apart by number and farther out, as seeds in a sunflower. The
/// hundredth is 15 m away.
Place FollowPlace(uint32_t number, float x, float z);

struct KeepingUp {
  bool moving = false;
  bool running = false;
  /// In m/s.
  float x = 0.0f;
  float z = 0.0f;
};

/// Running to its place already, as the world's way there leaves it.
KeepingUp AtARun(Place place, float x, float z);

/// The keys that take it to its place, for once a tick. It eases into a new
/// speed and a new way, and slows as it gets there.
protocol::Input KeepUp(KeepingUp& state, Place place, float x, float z,
                       bool they_run);

/// The monster that the player a bot follows is fighting.
class Assist {
 public:
  using Clock = std::chrono::steady_clock;

  void Hit(uint32_t monster, Clock::time_point now);

  void Hurt(Clock::time_point now);

  /// By id, or 0.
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
