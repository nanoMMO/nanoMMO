#ifndef NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
#define NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "client/figures/animator.h"
#include "client/ui/meeting.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What a merchant sells, in a tab per kind of item.
class MerchantWindow {
 public:
  /// The tabs, in their order.
  enum class Counter {
    kWeapons,
    kArmor,
    kClothes,
    kCompanions,
    kSupplies,
    kMaterials,
  };

  explicit MerchantWindow(const ItemTable& items) : items_(items) {}

  void Open(uint32_t npc, std::string name, std::vector<npcs::Ware> sells);

  bool open() const { return npc_.has_value(); }
  /// 0 while it's closed.
  uint32_t npc() const { return npc_.value_or(0); }
  void Close() { npc_.reset(); }

  std::optional<protocol::Buy> Build(const Company& company,
                                     const protocol::Inventory& bag);

 private:
  int LargestCounter() const;
  void BuildTabs();
  std::optional<protocol::Buy> BuildShelf(const protocol::Inventory& bag) const;
  void BuildPurse(uint32_t gold);

  const ItemTable& items_;
  std::optional<uint32_t> npc_;
  std::string name_;
  // Without empty ones.
  std::map<Counter, std::vector<npcs::Ware>> counters_;
  Counter picked_ = Counter::kWeapons;
  // Bought at once, of what stacks.
  uint32_t amount_ = 1;
};

/// The tab that an item is sold in.
MerchantWindow::Counter CounterOf(const items::Item& item);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
