#ifndef NANOMMO_TOOLS_BOT_BAG_H_
#define NANOMMO_TOOLS_BOT_BAG_H_

#include <optional>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Drinks a potion below half health, else equips an item with a free slot.
std::optional<protocol::ItemAction> Tend(const ItemTable& items,
                                         const protocol::Inventory& bag,
                                         int health, int max_health,
                                         bool can_drink);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BAG_H_
