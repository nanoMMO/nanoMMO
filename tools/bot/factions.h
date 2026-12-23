#ifndef NANOMMO_TOOLS_BOT_FACTIONS_H_
#define NANOMMO_TOOLS_BOT_FACTIONS_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "tools/bot/quests.h"

namespace nanommo {

/// Round robin by seed. 0 if the content has no factions.
uint32_t FactionFor(const Content& content, uint32_t seed);

/// The faction `turns` places after this one.
uint32_t RivalFaction(const Content& content, uint32_t faction,
                      std::size_t turns);

/// Errand to the faction's herald. nullopt if there is none in this land.
std::optional<Errand> Oath(const Content& content, uint32_t faction,
                           const protocol::World& seen, int land);

/// Sent once per second, with the names.
bool Sworn(const protocol::World& seen);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_FACTIONS_H_
