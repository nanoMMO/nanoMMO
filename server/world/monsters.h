#ifndef NANOMMO_SERVER_WORLD_MONSTERS_H_
#define NANOMMO_SERVER_WORLD_MONSTERS_H_

#include <chrono>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "common/content/monsters.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/world/id_map.h"
#include "server/world/world.h"

namespace nanommo {

constexpr std::chrono::milliseconds kShortestRest{2000};
constexpr std::chrono::milliseconds kLongestRest{6000};

Monster MonsterOf(const monsters::Kind& kind, Coordinate x, Coordinate z,
                  int storey = 0);

/// index is into Lands().
void SpawnMonsters(World& land, int index, const MonsterTable& table);

/// Meters between the centers of two camps, at least.
constexpr float kCampSpacing = 19.0f;

/// Meters from a home in a camp to a gate of the town, at least. Past the
/// longest chase.
constexpr float kHomeFromAGate = 30.0f;
/// Meters from a home in a camp to the town wall, at least. Past the longest
/// wander.
constexpr float kHomeFromTheWall = 15.0f;

/// Deterministic from the terrain's seed. May return fewer than count.
std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count);

std::chrono::nanoseconds RandomRest(std::mt19937& random);

/// Meters from its middle that others keep clear of.
float RoomOf(const Monster& monster);

/// Depth of the water it hunts in. Without swims, as deep as players can stand,
/// who can fight there. Lava keeps it out.
float DeepestFor(const Monster& monster, const Terrain& terrain);

/// Whether the player is in water that the monster can't enter, and out of its
/// reach.
bool OutOfReach(const Monster& monster, const Player& player,
                const Terrain& terrain);

/// Whether a skill gets to a player over the heads of melee, from up to `reach`
/// meters away. Those with a `low` stay near the ground.
bool Shoots(const monsters::Skill& skill, float reach, Position from,
            Position at, const Terrain& terrain);

void Wander(Monster& monster, const IdMap<Player>& players,
            const std::vector<uint32_t>& around, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random);

/// Meters from home within which a monster goes for whoever hurt it. Counts
/// from the edge of its wandering, and from home for a boss.
float ChaseOf(const Monster& monster);

/// Highest threat within the chase, else the nearest in sight and within the
/// leash, else 0.
uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around, const Terrain& terrain);

/// One AI step: evade, pick a target, cast, attack or chase.
void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const Terrain& terrain,
          std::chrono::nanoseconds time, std::mt19937& random,
          Paths* paths = nullptr);

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_MONSTERS_H_
