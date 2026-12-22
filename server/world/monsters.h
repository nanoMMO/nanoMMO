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

/// The index is the land's place in Lands().
void SpawnMonsters(World& land, int index, const MonsterTable& table);

/// In meters between the middles of two camps, at least.
constexpr float kCampSpacing = 30.0f;

/// Picked by the terrain's seed, away from where players start. Returns fewer
/// than count when there's no room.
std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count);

std::chrono::nanoseconds RandomRest(std::mt19937& random);

void Wander(Monster& monster, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random);

/// Who has hurt it most, or else the nearest in sight, within its leash.
uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around, const Terrain& terrain);

/// In a castle it goes by its stairs and doors, which takes the paths.
void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const Terrain& terrain,
          std::chrono::nanoseconds time, std::mt19937& random,
          Paths* paths = nullptr);

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_MONSTERS_H_
