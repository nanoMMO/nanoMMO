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

/// Trades in one copy of a land. Offered items stay in the bag, and are checked
/// again on completion.
class Trades {
 public:
  /// Returns true if the trade opened, which takes a request from each side.
  bool Ask(uint32_t id, uint32_t other);

  uint32_t With(uint32_t id) const;

  const protocol::TradeSide& SideOf(uint32_t id) const;

  /// Incremented by each change to either offer.
  uint32_t RevisionOf(uint32_t id) const;

  /// True if the player offers the item in this slot, which locks the slot.
  bool Holds(uint32_t id, const protocol::Place& place) const;

  /// Replaces the previous offer and clears ready on both sides.
  absl::Status Offer(uint32_t id, const Inventory& bag, const ItemTable& items,
                     const protocol::TradeOffer& offer);

  /// Fails for an outdated revision. Returns true once both are ready.
  absl::StatusOr<bool> Ready(uint32_t id, bool ready, uint32_t revision);

  /// All or nothing. Clears ready on both sides if it fails.
  absl::Status Complete(uint32_t id, Inventory& bag, Inventory& other_bag,
                        const ItemTable& items);

  /// Also cancels pending requests. Returns the partner's id, or 0.
  uint32_t End(uint32_t id);

  /// Returns and clears the players whose trade changed.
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
