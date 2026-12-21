#include "server/world/monsters.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kCampsFromTheMiddle = 30.0f;

// Tries per camp before the land counts as full.
constexpr int kTriesEach = 50;

constexpr float kLowestCamp = 1.0f;
constexpr float kHighestCamp = 10.0f;

constexpr std::array<std::pair<float, float>, 3> kCampLayout = {{
    {-1.5f, 0.0f},
    {1.5f, 0.5f},
    {0.0f, -1.5f},
}};

// The square root spreads the places evenly, not bunched up around home.
void PickTarget(Monster& monster, const Terrain& terrain,
                std::mt19937& random) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const float angle = 2.0f * std::numbers::pi_v<float> * unit(random);
  const float distance = monster.wander * std::sqrt(unit(random));
  monster.target_x =
      InsideEdge(terrain, monster.home_x + distance * std::sin(angle));
  monster.target_z =
      InsideEdge(terrain, monster.home_z + distance * std::cos(angle));
}

bool Uses(const Monster& monster, uint32_t skill) {
  if (!monster.boss()) {
    return true;
  }
  const auto& skills = monster.phases[monster.phase].skills();
  return std::ranges::find(skills, skill) != skills.end();
}

// Something in its way counts as home, or a tree could keep it from resting.
void GoHome(Monster& monster, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random) {
  const float dx = monster.home_x - monster.x;
  const float dz = monster.home_z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float step =
      monster.run_speed * std::chrono::duration<float>(time).count();
  const Coordinate x = monster.x;
  const Coordinate z = monster.z;
  if (distance > step) {
    Prowl(terrain, monster.x, monster.z, x + dx / distance * step,
          z + dz / distance * step);
    monster.yaw = std::atan2(dx, dz);
    monster.motion = Motion::kRun;
  }
  if (distance <= step || (monster.x == x && monster.z == z)) {
    monster.x = monster.home_x;
    monster.z = monster.home_z;
    monster.evading = false;
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(random);
  }
}

}  // namespace

Monster MonsterOf(const monsters::Kind& kind, Coordinate x, Coordinate z) {
  const monsters::Fight& fight = kind.fight();
  return {.kind = kind.id(),
          .x = x,
          .z = z,
          .level = static_cast<int>(kind.level()),
          .max_health = static_cast<int>(kind.max_health()),
          .experience = kind.experience(),
          .damage = static_cast<int>(fight.damage()),
          .swing_time = std::chrono::milliseconds(fight.swing_ms()),
          .hit_time = std::chrono::milliseconds(fight.hit_ms()),
          .reach = fight.reach(),
          .sight = fight.sight(),
          .leash = fight.leash(),
          .wander = fight.wander(),
          .walk_speed = fight.walk_speed() > 0.0f ? fight.walk_speed()
                                                  : World::kWalkSpeed,
          .run_speed =
              fight.run_speed() > 0.0f ? fight.run_speed() : World::kRunSpeed,
          .skills = {kind.skills().begin(), kind.skills().end()},
          .phases = {kind.phases().begin(), kind.phases().end()},
          .respawn_time = kind.respawn_ms() > 0
                              ? std::chrono::milliseconds(kind.respawn_ms())
                              : World::kRespawnTime};
}

void SpawnMonsters(World& land, int index, const MonsterTable& table) {
  for (const monsters::Spawn& spawn : table.spawns) {
    if (LandNamed(spawn.land()) == index) {
      land.Spawn(MonsterOf(table.kinds.at(spawn.kind()), spawn.x(), spawn.z()));
    }
  }
  // Dealt out in turn from one spread, as places of their own come out the same
  // for each kind, from the same seed.
  std::vector<std::pair<float, std::uint32_t>> deal;
  for (const monsters::Camps& camps : table.camps) {
    if (LandNamed(camps.land()) != index) {
      continue;
    }
    for (std::uint32_t i = 0; i < camps.count(); ++i) {
      deal.emplace_back(
          (static_cast<float>(i) + 0.5f) / static_cast<float>(camps.count()),
          camps.kind());
    }
  }
  std::ranges::stable_sort(deal, {},
                           [](const auto& turn) { return turn.first; });
  const Terrain& terrain = land.terrain();
  const std::vector<std::pair<float, float>> places =
      Camps(terrain, static_cast<int>(deal.size()));
  for (std::size_t i = 0; i < places.size(); ++i) {
    const monsters::Kind& kind = table.kinds.at(deal[i].second);
    const auto& [camp_x, camp_z] = places[i];
    for (const auto& [x, z] : kCampLayout) {
      if (terrain.Walkable(camp_x + x, camp_z + z)) {
        land.Spawn(MonsterOf(kind, camp_x + x, camp_z + z));
      }
    }
  }
}

std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count) {
  std::mt19937 random(terrain.seed());
  std::uniform_real_distribution<float> place(-terrain.edge(), terrain.edge());
  std::vector<std::pair<float, float>> camps;
  // A place too near a camp is thrown again, which spreads them evenly.
  const auto spaced = [&camps](float x, float z) {
    return std::ranges::none_of(camps, [x, z](const auto& camp) {
      return std::hypot(camp.first - x, camp.second - z) < kCampSpacing;
    });
  };
  for (int tries = 0; tries < kTriesEach * count && std::ssize(camps) < count;
       ++tries) {
    const float x = place(random);
    const float z = place(random);
    const float height = terrain.Height(x, z);
    if (std::hypot(x, z) >= kCampsFromTheMiddle && height >= kLowestCamp &&
        height <= kHighestCamp && terrain.Walkable(x, z) &&
        !terrain.InTown(x, z) && spaced(x, z)) {
      camps.emplace_back(x, z);
    }
  }
  return camps;
}

std::chrono::nanoseconds RandomRest(std::mt19937& random) {
  std::uniform_int_distribution<int> ms(kShortestRest.count(),
                                        kLongestRest.count());
  return std::chrono::milliseconds(ms(random));
}

void Wander(Monster& monster, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random) {
  if (monster.motion == Motion::kIdle) {
    monster.rest -= time;
    if (monster.rest > std::chrono::nanoseconds::zero()) {
      return;
    }
    PickTarget(monster, terrain, random);
    monster.motion = Motion::kWalk;
  }

  const float dx = monster.target_x - monster.x;
  const float dz = monster.target_z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float step =
      monster.walk_speed * std::chrono::duration<float>(time).count();
  const Coordinate x = monster.x;
  const Coordinate z = monster.z;
  if (distance <= step) {
    Prowl(terrain, monster.x, monster.z, monster.target_x, monster.target_z);
  } else {
    Prowl(terrain, monster.x, monster.z, x + dx / distance * step,
          z + dz / distance * step);
    monster.yaw = std::atan2(dx, dz);
  }
  if (distance <= step || (monster.x == x && monster.z == z)) {
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(random);
  }
}

uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around) {
  const auto in_leash = [&monster](const Player& player) {
    return !player.unseen && player.motion != Motion::kDead &&
           std::hypot(player.x - monster.home_x, player.z - monster.home_z) <=
               monster.leash;
  };
  // Seen or not, or a kick out of sight would make it forget them.
  uint32_t hated = 0;
  int most = 0;
  for (const auto& [id, threat] : monster.threat) {
    const auto player = players.find(id);
    if (player != players.end() && in_leash(player->second) &&
        (threat > most || (threat == most && id == monster.prey))) {
      hated = id;
      most = threat;
    }
  }
  if (hated != 0) {
    return hated;
  }
  uint32_t nearest = 0;
  float closest = monster.sight;
  for (const uint32_t id : around) {
    const Player& player = players.at(id);
    const float away = std::hypot(player.x - monster.x, player.z - monster.z);
    if (in_leash(player) && away <= closest) {
      nearest = id;
      closest = away;
    }
  }
  return nearest;
}

void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const Terrain& terrain,
          std::chrono::nanoseconds time, std::mt19937& random) {
  if (monster.evading) {
    GoHome(monster, terrain, time, random);
    return;
  }
  monster.prey = Spot(monster, players, around);
  // A boss heals, or a lost fight would leave it weaker for the next.
  if (!monster.threat.empty() && !monster.threat.contains(monster.prey)) {
    monster.threat.clear();
    if (monster.boss()) {
      monster.evading = true;
      monster.health = monster.max_health;
      monster.phase = 0;
      monster.prey = 0;
      GoHome(monster, terrain, time, random);
      return;
    }
  }
  if (monster.prey == 0) {
    if (monster.motion == Motion::kRun) {
      monster.motion = Motion::kIdle;
      monster.rest = RandomRest(random);
    }
    Wander(monster, terrain, time, random);
    return;
  }

  const Player& player = players.at(monster.prey);
  const float dx = player.x - monster.x;
  const float dz = player.z - monster.z;
  const float distance = std::hypot(dx, dz);
  monster.yaw = std::atan2(dx, dz);
  // It stands and faces the player while the skill's shape shows.
  for (const monsters::Skill& skill : monster.skills) {
    if (Uses(monster, skill.id()) && distance <= skill.range() &&
        !monster.cooldowns.contains(skill.id())) {
      monster.motion = Motion::kSkill;
      monster.casting = skill;
      monster.cast = std::chrono::nanoseconds::zero();
      monster.cast_x = monster.x;
      monster.cast_z = monster.z;
      monster.cooldowns[skill.id()] =
          std::chrono::milliseconds(skill.cooldown_ms());
      return;
    }
  }
  if (distance <= monster.reach) {
    monster.motion = Motion::kAttack;
    monster.swing = std::chrono::nanoseconds::zero();
    return;
  }
  // Inside its reach, or rounding could leave it running on the spot.
  const float step =
      std::min(monster.run_speed * std::chrono::duration<float>(time).count(),
               distance - monster.reach * World::kCloseIn);
  Prowl(terrain, monster.x, monster.z, monster.x + dx / distance * step,
        monster.z + dz / distance * step);
  monster.motion = Motion::kRun;
}

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random) {
  monster.respawn -= time;
  if (monster.respawn > std::chrono::nanoseconds::zero()) {
    return;
  }
  monster.x = monster.home_x;
  monster.z = monster.home_z;
  monster.health = monster.max_health;
  monster.phase = 0;
  monster.motion = Motion::kIdle;
  monster.threat.clear();
  monster.rest = RandomRest(random);
}

}  // namespace nanommo
