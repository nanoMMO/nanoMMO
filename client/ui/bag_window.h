#ifndef NANOMMO_CLIENT_UI_BAG_WINDOW_H_
#define NANOMMO_CLIENT_UI_BAG_WINDOW_H_

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

ImU32 RarityColor(const ItemTable& items, const items::Stack& stack);

std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack);

/// ItemLines() for the foot of the bag, which has room for three under the
/// name. The slot that it's worn in gives way to the others.
std::vector<std::string> FootLines(const ItemTable& items,
                                   const items::Stack& stack, bool offered);

/// Lowercase, such as "armor".
const char* StatName(items::Stat stat);

void StackTooltip(const ItemTable& items, const items::Stack& stack);

/// The weapon in the main hand if it takes the off hand as well, or nullptr.
const items::Item* TwoHanded(const ItemTable& items,
                             const protocol::Inventory& bag);

std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag);

/// Use, equip or unequip, for a double click.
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

  std::optional<items::Stack> TakeLink() {
    return std::exchange(link_, std::nullopt);
  }

 private:
  std::optional<protocol::ItemAction> BuildWorn(const protocol::Inventory& bag,
                                                float slot);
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
