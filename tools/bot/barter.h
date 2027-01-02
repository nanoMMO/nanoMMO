#ifndef NANOMMO_TOOLS_BOT_BARTER_H_
#define NANOMMO_TOOLS_BOT_BARTER_H_

#include <cstdint>
#include <map>
#include <optional>

#include "common/content/npcs.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// In gold, by item. Items that no merchant sells are left out.
std::map<uint32_t, uint32_t> Prices(const NpcTable& npcs);

/// A bot's next step in an open trade. It gives the stack in the bag that is
/// worth the most without being worth more than what's offered to it, and is
/// ready once the partner is. nullopt while there is nothing to do.
std::optional<protocol::TradeAction> Barter(
    const std::map<uint32_t, uint32_t>& prices, const protocol::Inventory& bag,
    const protocol::Trade& trade);

/// The bag slot of a stack to destroy for the bag to have room for what's
/// offered, which is one of an item that the bot has twice. nullopt if there is
/// room, or no such stack. A bot would pick up again what it drops.
std::optional<uint32_t> InTheWayOfTrade(const protocol::Inventory& bag,
                                        const protocol::Trade& trade);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BARTER_H_
