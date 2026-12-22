#ifndef NANOMMO_CLIENT_UI_BAG_WINDOW_H_
#define NANOMMO_CLIENT_UI_BAG_WINDOW_H_

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack);

/// In lower case, such as armour.
const char* StatName(items::Stat stat);

void StackTooltip(const ItemTable& items, const items::Stack& stack);

uint32_t TintOf(const items::Item* item);

std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag);

/// What double-clicking the stack does, which is to use, wear or take it off.
std::optional<protocol::ItemAction> QuickAction(const ItemTable& items,
                                                const protocol::Inventory& bag,
                                                const protocol::Place& place);

/// A click with Shift copies the stack to linked. With front, that's the one
/// pointed at last, which is shown there and not in a tooltip.
std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked = false,
    std::optional<items::Stack>* linked = nullptr,
    std::optional<protocol::Place>* front = nullptr);

/// A slot that doesn't drag. Returns whether it was clicked.
bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge = 0);

/// Where an item dropped on the current ImGui target was dragged from.
std::optional<protocol::Place> AcceptItem();

/// The bag, on I. Build it each frame, open or not.
class BagWindow {
 public:
  explicit BagWindow(const ItemTable& items) : items_(items) {}

  bool* mutable_visible() { return &visible_; }
  bool visible() const { return visible_; }
  void Toggle() { visible_ = !visible_; }

  std::optional<protocol::ItemAction> Build(
      const protocol::Inventory& bag, const protocol::TradeSide& offered = {});

  /// The stack the player clicked with Shift, once, for the chat to link.
  std::optional<items::Stack> TakeLink() {
    return std::exchange(link_, std::nullopt);
  }

 private:
  /// What's worn, and the gold, beside the woodcut's bag.
  std::optional<protocol::ItemAction> BuildWorn(const protocol::Inventory& bag,
                                                float slot);
  /// What the item picked is, on a block of ink at the sheet's foot.
  void BuildFront(const protocol::Inventory& bag,
                  const protocol::TradeSide& offered);
  std::optional<protocol::ItemAction> BuildThrowAway(
      const protocol::Inventory& bag);

  const ItemTable& items_;
  bool visible_ = false;
  std::optional<protocol::Place> throwing_;
  std::optional<items::Stack> link_;
  std::optional<protocol::Place> front_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BAG_WINDOW_H_
