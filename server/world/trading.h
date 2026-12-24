#ifndef NANOMMO_SERVER_WORLD_TRADING_H_
#define NANOMMO_SERVER_WORLD_TRADING_H_

#include <cstdint>
#include <set>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"
#include "server/world/scene.h"
#include "server/world/trades.h"

namespace nanommo {

/// Trades between the players of a World. Trades has the rules of the offers.
class Trading {
 public:
  static constexpr float kReach = kTalkReach;

  explicit Trading(Scene& scene) : scene_(scene) {}

  /// Asks a player by name, or accepts if they asked first.
  absl::Status Ask(uint32_t id, std::string_view name);

  absl::Status Offer(uint32_t id, const protocol::TradeOffer& offer);

  /// revision is the last one the client saw. Returns the partner once done, or
  /// 0.
  absl::StatusOr<uint32_t> Ready(uint32_t id, bool ready, uint32_t revision);

  void Cancel(uint32_t id);

  /// Calls the trade off for a player who leaves.
  void Leave(uint32_t id);

  protocol::Trade Of(uint32_t id) const;

  /// True if the player offers the item in this slot, which locks the slot.
  bool Holds(uint32_t id, const protocol::Place& place) const {
    return trades_.Holds(id, place);
  }

  std::set<uint32_t> TakeNews() { return trades_.TakeNews(); }

 private:
  Scene& scene_;
  Trades trades_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TRADING_H_
