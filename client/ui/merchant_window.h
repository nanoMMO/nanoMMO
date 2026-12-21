#ifndef NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
#define NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A window with what a merchant sells, which opens when the player clicks the
/// merchant.
class MerchantWindow {
 public:
  explicit MerchantWindow(const ItemTable& items) : items_(items) {}

  void Open(uint32_t npc, std::string name, std::vector<npcs::Ware> sells);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  /// Draws the window, while it's open: each item with its price, and a button
  /// to buy one, once the player has the gold, over the gold in their bag.
  /// Returns what the player asks for.
  std::optional<protocol::Buy> Build(const std::vector<Figure>& figures,
                                     const protocol::Inventory& bag);

 private:
  const ItemTable& items_;
  std::optional<uint32_t> npc_;
  std::string name_;
  std::vector<npcs::Ware> sells_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
