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

/// Input queues of the world server and the offline client. Numbered inputs
/// apply one per tick, as client-side prediction expects.
class Inputs {
 public:
  /// Longer queues drop their oldest input. Bursts come from network jitter.
  static constexpr std::size_t kMostQueued = 5;

  /// A tick skips one input beyond this. A slow client frame sends two or
  /// three.
  static constexpr std::size_t kMostBehind = 3;

  /// A queue that stays this long for kSteadyTicks drops one, against latency.
  static constexpr std::size_t kMostSteady = 2;
  static constexpr int kSteadyTicks = 20;

  /// Lag compensation limit. Covers the interpolation delay and the round trip.
  static constexpr std::chrono::milliseconds kMostRewind{200};

  /// Queues a numbered input. Others apply at once, unless there is a queue.
  void Take(World& land, uint32_t id, const protocol::Input& input);

  void Apply(const std::function<World*(uint32_t)>& land_of);

  std::optional<uint32_t> acked(uint32_t id) const;

  void Leave(uint32_t id);

 private:
  /// Shortest queue length since the last check.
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
