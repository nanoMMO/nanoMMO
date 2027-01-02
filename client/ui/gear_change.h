#ifndef NANOMMO_CLIENT_UI_GEAR_CHANGE_H_
#define NANOMMO_CLIENT_UI_GEAR_CHANGE_H_

#include <span>
#include <string>
#include <vector>

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A combat stat that changes as the player puts an item on.
struct GearChange {
  /// Signed, such as "+1.5 damage a second".
  std::string words;
  bool better = false;
};

/// The weapon in the main hand if it takes the off hand as well, or nullptr.
const items::Item* TwoHanded(const ItemTable& items,
                             const protocol::Inventory& bag);

/// Where an item is worn. A second weapon goes to the off hand if it's free.
protocol::Place WornPlace(const ItemTable& items, const items::Item& item,
                          const protocol::Inventory& bag);

/// WorthOf() with the item on and what it replaces off, less WorthOf() now.
/// Empty for what can't be worn or changes nothing.
std::vector<GearChange> ChangesWith(const Content& content, int level,
                                    const protocol::Inventory& bag,
                                    const items::Stack& stack);

/// Whether something gets better and nothing worse.
bool AllBetter(std::span<const GearChange> changes);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GEAR_CHANGE_H_
