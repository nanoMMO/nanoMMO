#ifndef NANOMMO_TOOLS_BOT_FOLLOW_H_
#define NANOMMO_TOOLS_BOT_FOLLOW_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A bot's own place round the player it follows, from its number, 2.5, 3.75
/// or 5 m out at a turn of the golden angle per number, which spreads the
/// followers round them. It stays the same side of them wherever they go.
Place FollowPlace(uint32_t number, float x, float z);

/// How a bot near the player it follows keeps to its place, from one look to
/// the next.
struct KeepingUp {
  bool moving = false;
  bool running = false;
};

/// The keys that take a bot at x and z to its place near the player it
/// follows, slowing as it comes close, so that it stops on the place instead
/// of going past it and back. Once there it stands until the place is a
/// metre and a half off, and it runs while they run or it's more than 4 m
/// behind, walking again under 1.5 m.
protocol::Input KeepUp(KeepingUp& state, Place place, float x, float z,
                       bool they_run);

/// The monster the player a bot follows is fighting, which the bot fights
/// with them: one they swing at, one they hit, or after a blow on them the
/// nearest within 6 m of them. Once 8 s pass without one of those, or it's
/// dead, gone or 20 m from them, they've stopped fighting it.
class Assist {
 public:
  using Clock = std::chrono::steady_clock;

  /// They hit the monster, by its id.
  void Hit(uint32_t monster, Clock::time_point now);

  /// Something hurt them.
  void Hurt(Clock::time_point now);

  /// The monster to fight, by its id, from them and the monsters by id as the
  /// world has them, or 0.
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
