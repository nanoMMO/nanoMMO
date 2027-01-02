#ifndef NANOMMO_TOOLS_BOT_FOLLOW_H_
#define NANOMMO_TOOLS_BOT_FOLLOW_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Sunflower spiral, golden angle between places, for the even crowd of
/// tools/bench/network. The hundredth is 15 m out. See CrowdSpotOf() for the
/// bots.
Place FollowPlace(uint32_t number, float x, float z);

struct KeepingUp {
  bool moving = false;
  bool running = false;
  /// m/s.
  float x = 0.0f;
  float z = 0.0f;
};

/// How a follower moves. Meters from the follower's place, unless noted.
struct Gait {
  /// Seconds to close the gap.
  float closing = 0.6f;
  /// Stops closer than `there`, and sets off again beyond `set_off`.
  float there = 0.5f;
  float set_off = 1.5f;
  float run_from = 4.0f;
  float walk_under = 1.5f;
  /// Fraction of the full speed, up to twice `run_from`.
  float pace = 1.0f;
  /// Radians off the straight line while far.
  float bend = 0.0f;
};

/// The gate that a player last seen at (x, z) of a land went through, or
/// nullptr. A dungeon counts with `together` alone, for the player's party,
/// which shares a copy.
const Gate* GateTaken(int land, float x, float z, bool together = false);

/// Bots that follow a player into a dungeon at a time. The corridors are 5 m
/// wide.
inline constexpr std::size_t kMostDelvers = 9;

/// Where the town's keeper sends a follower that lost the player.
enum class Rejoins { kPlayer, kTown, kWaits };

/// `delves` for the kMostDelvers that go into dungeons. `seen_in` is the land
/// where a bot sees the player, or nullopt. The others wait for that, since a
/// player who is out of sight may be in a dungeon.
Rejoins RejoinsAt(bool delves, std::optional<int> seen_in);

/// State after walk_to, which arrives at running speed.
KeepingUp AtARun(Place place, float x, float z);

/// Movement keys toward the place, with eased speed and direction. Call once
/// per tick.
protocol::Input KeepUp(KeepingUp& state, Place place, float x, float z,
                       bool they_run, const Gait& gait = {});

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
