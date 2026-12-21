#ifndef NANOMMO_CLIENT_UI_TRADE_WINDOW_H_
#define NANOMMO_CLIENT_UI_TRADE_WINDOW_H_

#include <cstdint>
#include <optional>
#include <utility>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The side's offer, as a message that asks for it again.
protocol::TradeOffer OfferOf(const protocol::TradeSide& side);

/// A change resets both sides, and closing calls the trade off.
class TradeWindow {
 public:
  explicit TradeWindow(const ItemTable& items) : items_(items) {}

  std::optional<protocol::TradeAction> Build(const protocol::Trade& trade);

 private:
  const ItemTable& items_;
  uint32_t gold_ = 0;
  bool typing_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TRADE_WINDOW_H_
