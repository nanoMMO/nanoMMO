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

class MerchantWindow {
 public:
  explicit MerchantWindow(const ItemTable& items) : items_(items) {}

  void Open(uint32_t npc, std::string name, std::vector<npcs::Ware> sells);

  bool open() const { return npc_.has_value(); }
  /// 0 while it's closed.
  uint32_t npc() const { return npc_.value_or(0); }
  void Close() { npc_.reset(); }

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
