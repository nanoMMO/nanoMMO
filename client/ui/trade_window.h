#ifndef NANOMMO_CLIENT_UI_TRADE_WINDOW_H_
#define NANOMMO_CLIENT_UI_TRADE_WINDOW_H_

#include <cstdint>
#include <optional>
#include <utility>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What a side of a trade offers, as an offer that asks for it again: its
/// places in the bag, in order, and its gold.
protocol::TradeOffer OfferOf(const protocol::TradeSide& side);

/// A trade with another player, in a window open while it lasts, your offer on
/// the left, dragged from the bag, theirs on the right. Ready slots light
/// green, a change resets both sides, and closing calls the trade off.
class TradeWindow {
 public:
  explicit TradeWindow(const ItemTable& items) : items_(items) {}

  /// Draws it while there's a trade. Returns what the player does, which the
  /// server does, or says in the chat why not.
  std::optional<protocol::TradeAction> Build(const protocol::Trade& trade);

 private:
  const ItemTable& items_;
  /// The gold being typed, which is the offer's while nobody's typing.
  uint32_t gold_ = 0;
  bool typing_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TRADE_WINDOW_H_
