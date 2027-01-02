#ifndef NANOMMO_SERVER_WORLD_MONSTERS_H_
#define NANOMMO_SERVER_WORLD_MONSTERS_H_

#include <chrono>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "common/content/content.h"
#include "common/content/monsters.h"
#include "common/terrain/ground.h"
#include "common/terrain/paths.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"
#include "server/world/id_map.h"
#include "server/world/world.h"

namespace nanommo {

Monster MonsterOf(const monsters::Kind& kind, Coordinate x, Coordinate z,
                  int storey = 0);

/// Where a monster spawns, which it strolls around and comes back to.
struct Home {
  uint32_t kind = 0;
  Position at;
};

/// The homes in a land, by the index into Lands(). They follow from the content
/// and the terrain's seed, which the client has too.
std::vector<Home> HomesIn(const Terrain& terrain, int land,
                          const Content& content);

/// `land` is an index into Lands().
void SpawnMonsters(World& world, int land, const Content& content);

/// Meters between the centers of two camps, and from one to a fixed home or to
/// a place that a quest sends players to, at least. Past the sight and the
/// wander of the homes in it.
constexpr float kCampSpacing = 19.0f;

/// Meters from a home in a camp to a gate of the town, at least. Past the
/// longest chase.
constexpr float kHomeFromAGate = 30.0f;
/// Meters from a home in a camp to the town wall, at least. Past the longest
/// wander.
constexpr float kHomeFromTheWall = 15.0f;
/// Meters from the middle of a camp to a road over a neck, at least. Leaves
/// about as many camps in a land as it has without the necks.
constexpr float kHomeFromARoad = 30.0f;
/// Meters from the middle of a camp to the water under a fall, at least. The
/// homes lie 5 m around the middle.
constexpr float kHomeFromAPool = 8.5f;

/// Deterministic from the terrain's seed and the fixed `homes` in the land. May
/// return fewer than count.
std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count,
                                           const std::vector<Place>& homes);

/// Between two strolls.
std::chrono::nanoseconds RandomRest(const Monster& monster,
                                    std::mt19937& random);

/// Meters from the monster's middle that others keep clear of.
float RoomOf(const Monster& monster);

/// Distance from the prey where a monster stops, within reach and with the
/// prey outside the body. Meters.
float StopsAt(const Monster& monster);

/// Depth of the water it hunts in. Without swims, as deep as players can stand,
/// who can fight there. Lava keeps it out. `terrain` is the tile of the place.
float DeepestFor(const Monster& monster, const Terrain& terrain);

/// Prowl() into water as deep as it hunts in there.
void Hurry(const Monster& monster, const WorldGround& ground, Position& at,
           Coordinate to_x, Coordinate to_z);

/// Whether the player is out of the monster's reach where it can't follow, in
/// water that it keeps out of, on wings, or off the island in the sky.
bool OutOfReach(const Monster& monster, const Player& player,
                const WorldGround& ground);

/// Whether a skill gets to a player over the heads of melee, from up to `reach`
/// meters away. Those with a `low` stay near the ground.
bool Shoots(const monsters::Skill& skill, float reach, Position from,
            Position at, const WorldGround& ground);

void Wander(Monster& monster, const IdMap<Player>& players,
            const std::vector<uint32_t>& around, const WorldGround& ground,
            std::chrono::nanoseconds time, std::mt19937& random);

/// Meters from home within which a monster goes for whoever hurt it. Counts
/// from the edge of where it wanders, and from home for a boss.
float ChaseOf(const Monster& monster);

/// Highest threat within the chase, else the nearest in sight and within the
/// leash, else 0.
uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around, const WorldGround& ground);

/// One AI step: evade, pick a target, cast, attack or chase.
void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const WorldGround& ground,
          std::chrono::nanoseconds time, std::mt19937& random,
          Paths* paths = nullptr);

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_MONSTERS_H_
