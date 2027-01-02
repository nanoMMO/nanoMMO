#ifndef NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
#define NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "client/ui/meeting.h"
#include "common/content/content.h"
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

  explicit MerchantWindow(const Content& content)
      : content_(content), items_(content.items) {}

  void Open(uint32_t npc, std::string name, std::vector<npcs::Ware> sells);

  bool open() const { return npc_.has_value(); }
  /// 0 while it's closed.
  uint32_t npc() const { return npc_.value_or(0); }
  void Close() { npc_.reset(); }

  std::optional<protocol::Buy> Build(const Company& company,
                                     const protocol::Inventory& bag);

  /// Whether a purchase has come since the last call.
  bool TakeBought() { return std::exchange(came_, false); }

 private:
  /// The last item asked for, with what the bag had of it and the gold in the
  /// frame before.
  struct Order {
    uint32_t item = 0;
    uint32_t had = 0;
    uint32_t gold = 0;
    /// Seconds of ImGui::GetTime(), until which its row says "Bought".
    double shown_until = 0.0;
  };

  void Receive(const protocol::Inventory& bag);
  bool JustBought(uint32_t item) const;
  int LargestCounter() const;
  void BuildTabs();
  std::optional<protocol::Buy> BuildShelf(const protocol::Inventory& bag,
                                          int level) const;
  void BuildPurse(uint32_t gold);

  const Content& content_;
  const ItemTable& items_;
  std::optional<uint32_t> npc_;
  std::string name_;
  // Without empty ones.
  std::map<Counter, std::vector<npcs::Ware>> counters_;
  Counter picked_ = Counter::kWeapons;
  // Bought at once, of what stacks.
  uint32_t amount_ = 1;
  std::optional<Order> order_;
  bool came_ = false;
};

/// The tab that an item is sold in.
MerchantWindow::Counter CounterOf(const items::Item& item);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MERCHANT_WINDOW_H_
