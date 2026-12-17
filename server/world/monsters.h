#ifndef NANOMMO_SERVER_WORLD_MONSTERS_H_
#define NANOMMO_SERVER_WORLD_MONSTERS_H_

#include <chrono>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "common/content/monsters.h"
#include "common/terrain/terrain.h"
#include "server/world/id_map.h"
#include "server/world/world.h"

namespace nanommo {

constexpr std::chrono::milliseconds kShortestRest{2000};
constexpr std::chrono::milliseconds kLongestRest{6000};

Monster MonsterOf(const monsters::Kind& kind, Coordinate x, Coordinate z);

/// Spawns the land's monsters from the table's spawns and camps. The index is
/// the land's place in Lands().
void SpawnMonsters(World& land, int index, const MonsterTable& table);

/// In metres between the middles of two camps, at least.
constexpr float kCampSpacing = 30.0f;

/// Camp places picked by the terrain seed, between beach and rock, away from
/// the middle where players start, and at least kCampSpacing apart. Returns
/// count of them, or as many as its tries find room for.
std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count);

std::chrono::nanoseconds RandomRest(std::mt19937& random);

void Wander(Monster& monster, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random);

/// The player the monster goes for: the one who's hurt it most, seen or not,
/// or else the nearest it can see of those around it, by their ids, either way
/// within its leash of its home.
uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around);

/// Goes for the player Spot finds, and once nobody who's hurt the monster is
/// left within its leash, forgets them. A boss goes home then, at full health
/// and in its first phase, and nothing hurts it on its way.
void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const Terrain& terrain,
          std::chrono::nanoseconds time, std::mt19937& random);

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_MONSTERS_H_
