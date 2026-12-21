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

/// What a tooltip says of the stack: its item's name, where it's worn, what
/// it adds, what this one rolled, what using one does, and how many stack.
std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack);

/// Shows the tooltip of the stack as the bag has it, over what the mouse is
/// on, such as the link to an item in a line of chat.
void StackTooltip(const ItemTable& items, const items::Stack& stack);

/// The colour of the item's icon, from its tint, or the paper's.
uint32_t TintOf(const items::Item* item);

/// The first slot of the bag with nothing in it, if it has one.
std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag);

/// What double-clicking the stack at the place does: in the bag, using it if
/// it's used, or else wearing it if it's worn, and taking it off if it's worn
/// now, into the first empty slot of the bag.
std::optional<protocol::ItemAction> QuickAction(const ItemTable& items,
                                                const protocol::Inventory& bag,
                                                const protocol::Place& place);

/// Draws a bag or worn slot, returning what the player drags, double-clicks or
/// right-clicks on it for the server to do or refuse. A locked slot, offered in
/// a trade, ignores the mouse and shows its item faint. Given linked, a click
/// with Shift puts a copy of the stack there, for a line of chat to link.
std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked = false,
    std::optional<items::Stack>* linked = nullptr);

/// Draws a stack, or nothing, in a slot of the size that doesn't drag: its
/// icon, how many, and its lines when the mouse is over it, with the edge
/// lit in the colour, if there's one. Returns whether it was clicked.
bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge = 0);

/// Within a drag and drop target: where the item that's let go of over it was
/// dragged from, in the bag or worn, once it's let go of.
std::optional<protocol::Place> AcceptItem();

/// The bag, in a window that I toggles. An item dropped outside a window is
/// thrown away once the player confirms, and it's built each frame, open or
/// not, to catch one dropped from what's worn.
class BagWindow {
 public:
  explicit BagWindow(const ItemTable& items) : items_(items) {}

  bool* mutable_visible() { return &visible_; }
  bool visible() const { return visible_; }
  void Toggle() { visible_ = !visible_; }

  /// What's offered in a trade stays in its slot until the trade's over.
  std::optional<protocol::ItemAction> Build(
      const protocol::Inventory& bag, const protocol::TradeSide& offered = {});

  /// The stack the player clicked with Shift, once, for the chat to link.
  std::optional<items::Stack> TakeLink() {
    return std::exchange(link_, std::nullopt);
  }

 private:
  /// Asks whether to throw away what's at throwing_.
  std::optional<protocol::ItemAction> BuildThrowAway(
      const protocol::Inventory& bag);

  const ItemTable& items_;
  bool visible_ = false;
  std::optional<protocol::Place> throwing_;
  std::optional<items::Stack> link_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BAG_WINDOW_H_
