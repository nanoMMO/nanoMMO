#ifndef NANOMMO_TOOLS_BOT_FACTIONS_H_
#define NANOMMO_TOOLS_BOT_FACTIONS_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "tools/bot/quests.h"

namespace nanommo {

/// Each faction in turn by the seed, or 0 for content without one.
uint32_t FactionFor(const Content& content, uint32_t seed);

/// The faction `turns` after this one, for a town's guilds to be rivals.
uint32_t RivalFaction(const Content& content, uint32_t faction,
                      std::size_t turns);

/// To its herald, in sight or where the NPCs file has them, if in this land.
std::optional<Errand> Oath(const Content& content, uint32_t faction,
                           const protocol::World& seen, int land);

/// The world says once a second, with the names.
bool Sworn(const protocol::World& seen);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_FACTIONS_H_
