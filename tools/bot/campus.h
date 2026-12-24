#ifndef NANOMMO_TOOLS_BOT_CAMPUS_H_
#define NANOMMO_TOOLS_BOT_CAMPUS_H_

#include <cstdint>
#include <limits>
#include <optional>
#include <random>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "tools/bot/quests.h"

namespace nanommo {

/// Seconds left at which the bots stop joining.
inline constexpr uint32_t kLastMarch = 60;

/// Seconds before the fight at which a town bot leaves for the lobby.
inline constexpr uint32_t kOffToTheLobby = 180;

/// Whether a battle draws the bots of a town in.
bool Calls(const protocol::Battle& battle);

/// In meters, a walk of a few seconds.
inline constexpr float kNearTheHerald = 45.0f;

inline constexpr float kAnywhere = std::numeric_limits<float>::infinity();

/// Meters. Defenders fight rivals this close first.
inline constexpr float kDefend = 6.0f;

/// Meters, about the radius of a standard's court and of a base with the way
/// in.
inline constexpr float kAtAStandard = 20.0f;
inline constexpr float kAtABase = 40.0f;

/// Meters at which a bot without a target goes for a rival.
inline constexpr float kRival = 25.0f;

/// Half of the bots defend against rivals, the others go for the bosses.
inline bool Defends(uint32_t number) { return number % 2 == 1; }

/// Standards the faction has to hold before its bots attack the towers.
inline constexpr uint32_t kStorm = 2;

/// 0 without a faction, or until the world sends it, once per second.
uint32_t FactionOf(const protocol::World& seen);

/// Errand to the herald, if Campus Martius stays open for more than kLastMarch.
std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land);

/// Where a bot that a battle calls has to be brought, by its herald in the
/// first land that has one. nullopt within kNearTheHerald of it.
std::optional<Place> Muster(const Content& content, const protocol::World& seen,
                            int land, float x, float z, int storey);

/// Player id, or 0. within is in meters.
uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z, float within = kAnywhere);

/// Next stop on a walk around the lobby, inside of its columns. The numbers of
/// the bots alternate between the two directions.
Place AroundTheLobby(const campus::Room& room, uint32_t number, float x,
                     float z, std::mt19937& random);

uint32_t Held(uint32_t faction, const protocol::World& seen);

/// Monster id, or 0. Towers are recognized by their look. within is in meters.
uint32_t NearestTower(const Content& content, uint32_t faction,
                      const protocol::World& seen, float x, float z,
                      float within = kAnywhere);

struct Ground {
  Place at;
  /// An enemy's base with towers left, instead of a standard.
  bool storm = false;
};

/// Where a bot of the faction goes: to the base with the fewest towers left
/// from kStorm standards on, or by its number to one of the closest standards
/// that others have. nullopt with all held.
std::optional<Ground> NextGround(const Content& content, uint32_t faction,
                                 const protocol::World& seen, uint32_t number);

/// Id of the tower or boss to attack there, or 0 until it's in sight.
uint32_t Objective(const Content& content, uint32_t faction,
                   const protocol::World& seen, const Ground& ground, float x,
                   float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_CAMPUS_H_
