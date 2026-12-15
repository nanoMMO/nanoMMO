#ifndef NANOMMO_TOOLS_BOT_CAMPUS_H_
#define NANOMMO_TOOLS_BOT_CAMPUS_H_

#include <cstdint>
#include <limits>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "tools/bot/quests.h"

namespace nanommo {

/// In seconds: with this long left, or less, the heralds send nobody to
/// Campus Martius.
inline constexpr uint32_t kLastMarch = 60;

/// In metres: anywhere the bot can see.
inline constexpr float kAnywhere = std::numeric_limits<float>::infinity();

/// In metres: a rival this near, a bot that defends fights first, before a
/// standard's boss.
inline constexpr float kDefend = 6.0f;

/// Whether the bot fights a rival near it before a standard's boss: one in
/// two, by its number, so that a standard has some who fight for it, and some
/// who fight those round it.
inline bool Defends(uint32_t number) { return number % 2 == 1; }

/// Once its faction holds this many standards, a bot storms the towers by
/// the other bases before the standards, so that a faction that's won the
/// field's middle charges.
inline constexpr uint32_t kStorm = 2;

/// The faction the world shows the bot sworn to, which comes with its name,
/// once a second, or 0 for none.
uint32_t FactionOf(const protocol::World& seen);

/// A trip to the faction's herald for Campus Martius, for a sworn bot in the
/// land at its place in Lands(), while Campus Martius is open with over
/// kLastMarch left. It goes as Oath does, and is std::nullopt otherwise.
std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land);

/// The id of the nearest living player, other than the bot at x and z, that it
/// sees sworn to a faction other than the one given, within so many metres if
/// given, or 0. A faction of 0, not known yet, has no rivals.
uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z, float within = kAnywhere);

/// How many of Campus Martius's standards the world shows the faction
/// holding.
uint32_t Held(uint32_t faction, const protocol::World& seen);

/// The nearest tower standing that the bot at x and z can see, of a faction
/// other than its own, by its id, or 0 for none. A tower is a monster whose
/// kind's look is one.
uint32_t NearestTower(const Content& content, uint32_t faction,
                      const protocol::World& seen, float x, float z);

/// The id the bot at x and z goes for, or 0, the nearest rival tower in sight
/// once its faction holds kStorm standards, or else a living standard boss in
/// sight not fighting for it, picked by number to spread the faction's bots.
uint32_t Objective(const Content& content, uint32_t faction,
                   const protocol::World& seen, uint32_t number, float x,
                   float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_CAMPUS_H_
