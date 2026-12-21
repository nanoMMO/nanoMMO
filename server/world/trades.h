#ifndef NANOMMO_SERVER_WORLD_TRADES_H_
#define NANOMMO_SERVER_WORLD_TRADES_H_

#include <cstdint>
#include <map>
#include <set>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"
#include "server/world/inventory.h"

namespace nanommo {

/// The trades in one copy of a land. What's offered stays in its place, and is
/// checked again as the trade completes, as clients aren't trusted.
class Trades {
 public:
  /// Returns whether the trade opened, as it does if the other asked first.
  bool Ask(uint32_t id, uint32_t other);

  uint32_t With(uint32_t id) const;

  const protocol::TradeSide& SideOf(uint32_t id) const;

  /// Goes up with each change to either offer.
  uint32_t RevisionOf(uint32_t id) const;

  /// Whether the player offers what's there, which has to stay.
  bool Holds(uint32_t id, const protocol::Place& place) const;

  /// Offers whole stacks and gold, in place of the last offer. Both sides stop
  /// being ready.
  absl::Status Offer(uint32_t id, const Inventory& bag, const ItemTable& items,
                     const protocol::TradeOffer& offer);

  /// The revision is the one they saw. Returns whether both are ready now.
  absl::StatusOr<bool> Ready(uint32_t id, bool ready, uint32_t revision);

  /// Swaps all or none. After an error neither side is ready.
  absl::Status Complete(uint32_t id, Inventory& bag, Inventory& other_bag,
                        const ItemTable& items);

  /// Ends their asking too. Returns who they were trading with, or 0.
  uint32_t End(uint32_t id);

  /// Hands over the players whose trade has changed since the last call.
  std::set<uint32_t> TakeNews();

 private:
  struct Side {
    uint32_t with = 0;
    protocol::TradeSide offer;
    uint32_t revision = 0;
  };

  std::map<uint32_t, uint32_t> asked_;
  std::map<uint32_t, Side> sides_;
  std::set<uint32_t> news_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TRADES_H_
