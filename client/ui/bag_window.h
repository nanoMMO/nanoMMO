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

/// Lowercase, such as "armor".
const char* StatName(items::Stat stat);

void StackTooltip(const ItemTable& items, const items::Stack& stack);

std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag);

/// Action for a double click: use, equip or unequip.
std::optional<protocol::ItemAction> QuickAction(const ItemTable& items,
                                                const protocol::Inventory& bag,
                                                const protocol::Place& place);

/// Shift+click copies the stack to linked. If front is set, hovering stores the
/// place there instead of showing a tooltip.
std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked = false,
    std::optional<items::Stack>* linked = nullptr,
    std::optional<protocol::Place>* front = nullptr);

/// A slot without drag and drop. Returns true on a click.
bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge = 0);

/// Source of an item dropped on the current ImGui drop target.
std::optional<protocol::Place> AcceptItem();

/// Bag window, toggled by I. Call Build() each frame, open or not.
class BagWindow {
 public:
  explicit BagWindow(const ItemTable& items) : items_(items) {}

  bool* mutable_visible() { return &visible_; }
  bool visible() const { return visible_; }
  void Toggle() { visible_ = !visible_; }

  std::optional<protocol::ItemAction> Build(
      const protocol::Inventory& bag, const protocol::TradeSide& offered = {});

  /// Stack picked with Shift+click, for a chat link. Returned once.
  std::optional<items::Stack> TakeLink() {
    return std::exchange(link_, std::nullopt);
  }

 private:
  /// Equipped items and gold, next to the bag.
  std::optional<protocol::ItemAction> BuildWorn(const protocol::Inventory& bag,
                                                float slot);
  /// Details of the selected item at the bottom.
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
