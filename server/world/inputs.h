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

/// The players' inputs, in a world server or a client that plays alone.
/// A numbered input's keys wait for their tick.
class Inputs {
 public:
  /// More than this wait after the network held some back, and the oldest go.
  static constexpr std::size_t kMostQueued = 5;

  /// A slow frame sends two or three at once. Past this, a tick skips one.
  static constexpr std::size_t kMostBehind = 3;

  /// A queue that doesn't get this short in kSteadyTicks drops one input.
  static constexpr std::size_t kMostSteady = 2;
  static constexpr int kSteadyTicks = 20;

  /// The most a blow in a duel looks back, for what its client draws behind and
  /// the round trip.
  static constexpr std::chrono::milliseconds kMostRewind{200};

  /// Keys without a number are set at once, unless the player numbers theirs.
  void Take(World& land, uint32_t id, const protocol::Input& input);

  void Apply(const std::function<World*(uint32_t)>& land_of);

  std::optional<uint32_t> acked(uint32_t id) const;

  void Leave(uint32_t id);

 private:
  /// The fewest waiting at the start of a tick, since the last check.
  struct Steady {
    std::size_t fewest = std::numeric_limits<std::size_t>::max();
    int ticks = 0;
  };

  std::map<uint32_t, std::deque<protocol::Input>> queued_;
  std::map<uint32_t, uint32_t> acked_;
  std::map<uint32_t, Steady> steady_;
};

absl::Status DoItem(World& land, uint32_t id,
                    const protocol::ItemAction& action);

absl::Status DoCraft(World& land, uint32_t id,
                     const protocol::CraftAction& action);

absl::Status DoFish(World& land, uint32_t id,
                    const protocol::FishAction& action);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_INPUTS_H_
