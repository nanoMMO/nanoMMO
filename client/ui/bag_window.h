#ifndef NANOMMO_CLIENT_UI_BAG_WINDOW_H_
#define NANOMMO_CLIENT_UI_BAG_WINDOW_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "client/ui/gear_change.h"
#include "common/content/content.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

std::vector<std::string> ItemLines(const ItemTable& items,
                                   const items::Stack& stack);

/// ItemLines() for the foot of the bag, which has room for three under the
/// name. The slot that it's worn in gives way to the others.
std::vector<std::string> FootLines(const ItemTable& items,
                                   const items::Stack& stack, bool offered);

/// Lowercase, such as "armor".
const char* StatName(items::Stat stat);

void StackTooltip(const ItemTable& items, const items::Stack& stack);

std::optional<uint32_t> FirstEmptySlot(const protocol::Inventory& bag);

/// Use, equip or unequip, for a double click.
std::optional<protocol::ItemAction> QuickAction(const ItemTable& items,
                                                const protocol::Inventory& bag,
                                                const protocol::Place& place);

/// Shift+click copies the stack to linked. If front is set, hovering stores the
/// place there instead of showing a tooltip. `changes` of wearing it are in the
/// tooltip, with an arrow on the item if they're all better.
std::optional<protocol::ItemAction> ItemSlot(
    const ItemTable& items, const protocol::Inventory& bag,
    const protocol::Place& place, float size, bool locked = false,
    std::optional<items::Stack>* linked = nullptr,
    std::optional<protocol::Place>* front = nullptr,
    std::span<const GearChange> changes = {});

/// A slot without drag and drop. Returns true on a click.
bool StackSlot(const ItemTable& items, const items::Stack* stack, float size,
               uint32_t edge = 0, std::span<const GearChange> changes = {});

/// Source of an item dropped on the current ImGui drop target.
std::optional<protocol::Place> AcceptItem();

/// Bag window, toggled by I. Call Build() each frame, open or not.
class BagWindow {
 public:
  explicit BagWindow(const Content& content)
      : content_(content), items_(content.items) {}

  bool* mutable_visible() { return &visible_; }
  bool visible() const { return visible_; }
  void Toggle() { visible_ = !visible_; }

  /// `level` is the player's.
  std::optional<protocol::ItemAction> Build(
      const protocol::Inventory& bag, int level,
      const protocol::TradeSide& offered = {});

  std::optional<items::Stack> TakeLink() {
    return std::exchange(link_, std::nullopt);
  }

 private:
  std::optional<protocol::ItemAction> BuildWorn(const protocol::Inventory& bag,
                                                float slot);
  void BuildFront(const protocol::Inventory& bag, int level,
                  const protocol::TradeSide& offered);
  /// Empty for what is worn.
  std::vector<GearChange> ChangesAt(const protocol::Inventory& bag, int level,
                                    const protocol::Place& place) const;
  std::optional<protocol::ItemAction> BuildThrowAway(
      const protocol::Inventory& bag);

  const Content& content_;
  const ItemTable& items_;
  bool visible_ = false;
  std::optional<protocol::Place> throwing_;
  std::optional<items::Stack> link_;
  std::optional<protocol::Place> front_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BAG_WINDOW_H_
