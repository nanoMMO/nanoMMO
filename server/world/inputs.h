#ifndef NANOMMO_SERVER_WORLD_INPUTS_H_
#define NANOMMO_SERVER_WORLD_INPUTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <optional>

#include "absl/status/status.h"

#include "common/protocol/nanommo.pb.h"
#include "server/world/world.h"

namespace nanommo {

/// What each player's inputs do to the world, whoever runs it: a world server,
/// or a client that plays on its own. A numbered input's keys wait for their
/// tick, so that the client knows which tick each of its inputs moved it in.
class Inputs {
 public:
  /// A client sends an input a tick, so a few queue up only when the network
  /// holds some back and lets them through together. More than this, and the
  /// oldest go, so that a player doesn't fall further and further behind.
  static constexpr std::size_t kMostQueued = 5;

  /// A client sends one input per tick, but a slow frame sends two or three at
  /// once, which a queue of three allows. More means we're behind, and each
  /// tick skips one until caught up.
  static constexpr std::size_t kMostBehind = 3;

  /// Inputs leave as fast as they arrive, which keeps a burst's queue full and
  /// each input late. After a second with two or more waiting at each tick
  /// start, it drops one, until one waiting is the norm.
  static constexpr std::size_t kMostSteady = 2;
  static constexpr int kSteadyTicks = 20;

  /// How far back a numbered input's draw time goes for duel blows, 100 ms
  /// behind the newest world plus a round trip of 100 ms. Older times clamp
  /// here, which stops hits on where an opponent was, newer ones to now.
  static constexpr std::chrono::milliseconds kMostRewind{200};

  /// The input's keys: a numbered one's wait for their tick, and others are
  /// set at once, unless the player numbers theirs, when one that isn't is a
  /// copy of the last, sent with something else.
  void Take(World& land, uint32_t id, const protocol::Input& input);

  /// Each player's next waiting keys, a tick's worth, in their land.
  void Apply(const std::function<World*(uint32_t)>& land_of);

  /// The last of the player's numbered inputs applied, if any.
  std::optional<uint32_t> acked(uint32_t id) const;

  /// Forgets a player who's left.
  void Leave(uint32_t id);

 private:
  /// The fewest of a player's inputs waiting at the start of a tick, over the
  /// ticks since their queue was last checked.
  struct Steady {
    std::size_t fewest = std::numeric_limits<std::size_t>::max();
    int ticks = 0;
  };

  std::map<uint32_t, std::deque<protocol::Input>> queued_;
  std::map<uint32_t, uint32_t> acked_;
  std::map<uint32_t, Steady> steady_;
};

/// Moves, uses or throws away an item, as the action asks, or says why not,
/// in words for the player.
absl::Status DoItem(World& land, uint32_t id,
                    const protocol::ItemAction& action);

/// Starts making a recipe, or stops, as the action asks, or says why not, in
/// words for the player.
absl::Status DoCraft(World& land, uint32_t id,
                     const protocol::CraftAction& action);

/// Casts the player's line or reels it in, as the action says, or the error
/// says why not, in words for the player.
absl::Status DoFish(World& land, uint32_t id,
                    const protocol::FishAction& action);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_INPUTS_H_
