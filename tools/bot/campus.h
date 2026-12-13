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

/// A trip to its faction's herald, to go to Campus Martius, for a bot sworn
/// to one, in the land it's in, by its place in kLands, while Campus Martius
/// is open with over kLastMarch left: as Oath goes, to where the bot sees
/// them, or before then, to where they stand. Nothing otherwise.
std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land);

/// The nearest player but itself the bot at x and z can see, alive, sworn to
/// a faction other than the one given, by their id, within so many metres if
/// it's given, or 0 for none. A bot whose own faction it doesn't know yet, 0,
/// has no rivals.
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

/// What the bot at x and z goes for, by its id, or 0 for nothing. Once its
/// faction holds kStorm standards, the nearest rival tower it can see.
/// Otherwise, or with none, one of the standards' bosses it can see, alive,
/// that doesn't fight for its faction, a warden or a rival's guardian, by its
/// number among them, in the order of their ids, two numbers in a row to
/// each, one that defends and one that doesn't, so that a faction's bots
/// spread over them, and each has some of both.
uint32_t Objective(const Content& content, uint32_t faction,
                   const protocol::World& seen, uint32_t number, float x,
                   float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_CAMPUS_H_
