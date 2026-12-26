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
#include "common/terrain/paths.h"

namespace nanommo {

namespace {

constexpr float kCampsFromTheMiddle = 30.0f;

// Rejection sampling attempts per camp.
constexpr int kTriesEach = 50;

constexpr float kLowestCamp = 1.0f;
constexpr float kHighestCamp = 10.0f;

constexpr std::array<std::pair<float, float>, 3> kCampLayout = {{
    {-1.5f, 0.0f},
    {1.5f, 0.5f},
    {0.0f, -1.5f},
}};

// Repath interval while chasing around obstacles.
constexpr std::chrono::milliseconds kWayAgain{600};

// Meters. The least a hurt monster chases, past the range of most skills.
constexpr float kShortestChase = 14.0f;

// Meters. A path corner this close counts as reached.
constexpr float kTurnReach = 0.35f;

// Meters. Within this of a castle or a bridge a monster looks for a path.
constexpr float kDetour = 40.0f;

// Whether a home there is too close to the town wall or to one of its gates.
bool ByTheTown(const Terrain& terrain, float x, float z) {
  if (terrain.town() <= 0.0f) {
    return false;
  }
  if (terrain.FromMiddle(x, z) < terrain.TownEdge(x, z) + kHomeFromTheWall) {
    return true;
  }
  for (int way = 0; way < 4; ++way) {
    const Place gate = terrain.WayIn(way);
    if (std::hypot(gate.x - x, gate.z - z) < kHomeFromAGate) {
      return true;
    }
  }
  return false;
}

Position HomeOf(const Monster& monster) {
  return {
      .x = monster.home_x, .z = monster.home_z, .storey = monster.home_storey};
}

// sqrt makes the distribution uniform over the disk.
void PickTarget(Monster& monster, const Terrain& terrain,
                std::mt19937& random) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const float angle = 2.0f * std::numbers::pi_v<float> * unit(random);
  const float distance = monster.wander * std::sqrt(unit(random));
  const Position target =
      InsideEdge(terrain, monster.home_x + distance * std::sin(angle),
                 monster.home_z + distance * std::cos(angle));
  monster.target_x = target.x;
  monster.target_z = target.z;
}

// The target, or near floors above the ground the next corner of the path to
// it.
Position Ahead(Monster& monster, Position to, const Terrain& terrain,
               Paths* paths, std::chrono::nanoseconds time) {
  if (paths == nullptr || terrain.storeys() == nullptr ||
      !terrain.storeys()->Near(monster.x.metres(), monster.z.metres(),
                               to.x.metres(), to.z.metres(), kDetour) ||
      paths->Straight(terrain, At(monster), to)) {
    monster.way.clear();
    monster.way_left = std::chrono::nanoseconds::zero();
    return to;
  }
  monster.way_left -= time;
  if (monster.way_left <= std::chrono::nanoseconds::zero()) {
    monster.way = paths->Route(terrain, At(monster), to);
    monster.way_left = kWayAgain;
  }
  const auto passed = [&](Position turn) {
    return std::hypot(turn.x - monster.x, turn.z - monster.z) < kTurnReach;
  };
  while (!monster.way.empty() && passed(monster.way.front())) {
    monster.way.erase(monster.way.begin());
  }
  return monster.way.empty() ? to : monster.way.front();
}

bool Uses(const Monster& monster, uint32_t skill) {
  if (!monster.boss()) {
    return true;
  }
  const auto& skills = monster.phases[monster.phase].skills();
  return std::ranges::find(skills, skill) != skills.end();
}

// A blocked monster counts as home, or an obstacle could keep it evading.
void GoHome(Monster& monster, const Terrain& terrain,
            std::chrono::nanoseconds time, std::mt19937& random, Paths* paths) {
  const Position home = HomeOf(monster);
  const Position next = Ahead(monster, home, terrain, paths, time);
  const float dx = next.x - monster.x;
  const float dz = next.z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float step =
      monster.run_speed * std::chrono::duration<float>(time).count();
  const Position from = At(monster);
  Position at = from;
  if (distance > step) {
    Prowl(terrain, at, from.x + dx / distance * step,
          from.z + dz / distance * step, DeepestFor(monster, terrain));
    MoveTo(monster, at);
    monster.yaw = std::atan2(dx, dz);
    monster.motion = Motion::kRun;
  }
  if ((distance <= step && next == home) || at == from) {
    MoveTo(monster, home);
    monster.evading = false;
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(random);
  }
}

}  // namespace

Monster MonsterOf(const monsters::Kind& kind, Coordinate x, Coordinate z,
                  int storey) {
  const monsters::Fight& fight = kind.fight();
  return {.kind = kind.id(),
          .x = x,
          .z = z,
          .storey = storey,
          .level = static_cast<int>(kind.level()),
          .max_health = static_cast<int>(kind.max_health()),
          .experience = kind.experience(),
          .damage = static_cast<int>(fight.damage()),
          .swing_time = std::chrono::milliseconds(fight.swing_ms()),
          .hit_time = std::chrono::milliseconds(fight.hit_ms()),
          .reach = fight.reach(),
          .low = fight.low(),
          .sight = fight.sight(),
          .leash = fight.leash(),
          .wander = fight.wander(),
          .swims = fight.swims(),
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
      const Place at = land.terrain().InWorld({.x = spawn.x(), .z = spawn.z()});
      land.Spawn(
          MonsterOf(table.kinds.at(spawn.kind()), at.x, at.z, spawn.storey()));
    }
  }
  // Interleave the kinds over one list, since Camps() depends on the seed
  // alone.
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
  const auto by_the_town = [&terrain](float x, float z) {
    return std::ranges::any_of(kCampLayout, [&](const auto& home) {
      return ByTheTown(terrain, x + home.first, z + home.second);
    });
  };
  // Reject positions too close to another camp.
  const auto spaced = [&camps](float x, float z) {
    return std::ranges::none_of(camps, [x, z](const auto& camp) {
      return std::hypot(camp.first - x, camp.second - z) < kCampSpacing;
    });
  };
  for (int tries = 0; tries < kTriesEach * count && std::ssize(camps) < count;
       ++tries) {
    const LocalPlace own{.x = place(random), .z = place(random)};
    const auto [x, z] = terrain.InWorld(own);
    const float height = terrain.Height(x, z);
    if (std::hypot(own.x, own.z) >= kCampsFromTheMiddle &&
        height >= kLowestCamp && height <= kHighestCamp &&
        terrain.Walkable(x, z) && !terrain.Guarded(x, z) &&
        !by_the_town(x, z) && spaced(x, z)) {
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

float RoomOf(const Monster& monster) {
  static constexpr float kShareOfReach = 0.7f;
  return monster.reach * kShareOfReach;
}

float DeepestFor(const Monster& monster, const Terrain& terrain) {
  if (monster.swims) {
    return Terrain::kAnyDepth;
  }
  const IslandShape& shape = terrain.shape();
  return shape.liquid.lava() ? shape.wading
                             : std::max(shape.wading, shape.liquid.floats);
}

namespace {

// On wings, and too high for melee.
bool High(const Player& player, const Terrain& terrain) {
  return player.air.wings && Terrain::Aloft(terrain.Within(At(player)));
}

}  // namespace

bool Shoots(const monsters::Skill& skill, float reach, Position from,
            Position at, const Terrain& terrain) {
  return skill.low() <= 0.0f && DistanceBetween(from, at) <= reach &&
         terrain.Sees(from, at);
}

bool OutOfReach(const Monster& monster, const Player& player,
                const Terrain& terrain) {
  const Position from = At(monster);
  const Position at = At(player);
  if (High(player, terrain)) {
    return std::ranges::none_of(
        monster.skills, [&](const monsters::Skill& skill) {
          return Uses(monster, skill.id()) &&
                 Shoots(skill, skill.range(), from, at, terrain);
        });
  }
  if (at.storey != 0 || terrain.Height(at.x.metres(), at.z.metres()) >=
                            Terrain::kSeaLevel - DeepestFor(monster, terrain)) {
    return false;
  }
  float reach = monster.reach;
  for (const monsters::Skill& skill : monster.skills) {
    reach = std::max(reach, Uses(monster, skill.id()) ? skill.range() : 0.0f);
  }
  return DistanceBetween(from, terrain.Within(at)) > reach ||
         !terrain.Meets(from, at);
}

// Whether a step brings the monster onto a player that it isn't on already.
bool TreadsOn(const Monster& monster, Position to, const IdMap<Player>& players,
              const std::vector<uint32_t>& around) {
  return std::ranges::any_of(around, [&](uint32_t id) {
    const auto found = players.find(id);
    if (found == players.end() || found->second.unseen ||
        found->second.motion == Motion::kDead ||
        found->second.storey != to.storey) {
      return false;
    }
    const Position at = At(found->second);
    const float after = DistanceBetween(to, at);
    return after < RoomOf(monster) && after < DistanceBetween(At(monster), at);
  });
}

void Wander(Monster& monster, const IdMap<Player>& players,
            const std::vector<uint32_t>& around, const Terrain& terrain,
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
  const Position from = At(monster);
  // Out of the water it hunted in, and no deeper.
  const float deepest =
      monster.swims ? Terrain::kAnyDepth
                    : std::max(terrain.shape().wading, terrain.Depth(from));
  Position at = from;
  if (distance <= step) {
    Prowl(terrain, at, monster.target_x, monster.target_z, deepest);
  } else {
    Prowl(terrain, at, from.x + dx / distance * step,
          from.z + dz / distance * step, deepest);
    monster.yaw = std::atan2(dx, dz);
  }
  // Wandering stays on one storey.
  if (at.storey != from.storey || TreadsOn(monster, at, players, around)) {
    at = from;
  }
  MoveTo(monster, at);
  if (distance <= step || at == from) {
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(random);
  }
}

float ChaseOf(const Monster& monster) {
  return monster.boss()
             ? monster.leash
             : std::max(monster.leash + monster.wander, kShortestChase);
}

uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around, const Terrain& terrain) {
  const auto within = [&](const Player& player, float reach) {
    return !player.unseen && player.motion != Motion::kDead &&
           std::hypot(player.x - monster.home_x, player.z - monster.home_z) <=
               reach &&
           !OutOfReach(monster, player, terrain);
  };
  // Threat ignores line of sight, or hiding would reset the monster.
  uint32_t hated = 0;
  int most = 0;
  for (const auto& [id, threat] : monster.threat) {
    const auto player = players.find(id);
    if (player != players.end() && within(player->second, ChaseOf(monster)) &&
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
    if (within(player, monster.leash) && away <= closest &&
        (High(player, terrain) || terrain.Meets(At(monster), At(player)))) {
      nearest = id;
      closest = away;
    }
  }
  return nearest;
}

void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const Terrain& terrain,
          std::chrono::nanoseconds time, std::mt19937& random, Paths* paths) {
  if (monster.evading) {
    GoHome(monster, terrain, time, random, paths);
    return;
  }
  monster.prey = Spot(monster, players, around, terrain);
  // No attacker is left in reach. Bosses heal and walk home, and so do others
  // from an attacker in deep water or on wings, who could come back for more.
  if (!monster.threat.empty() && !monster.threat.contains(monster.prey)) {
    const bool escaped =
        std::ranges::any_of(monster.threat, [&](const auto& hit) {
          const auto player = players.find(hit.first);
          return player != players.end() &&
                 OutOfReach(monster, player->second, terrain);
        });
    monster.threat.clear();
    if (monster.prey == 0) {
      monster.motion = Motion::kIdle;
      monster.rest = RandomRest(random);
    }
    if (monster.boss() || escaped) {
      monster.evading = true;
      monster.health = monster.max_health;
      monster.phase = 0;
      monster.prey = 0;
      GoHome(monster, terrain, time, random, paths);
      return;
    }
  }
  if (monster.prey == 0) {
    if (monster.motion == Motion::kRun) {
      monster.motion = Motion::kIdle;
      monster.rest = RandomRest(random);
    }
    Wander(monster, players, around, terrain, time, random);
    return;
  }

  const Player& player = players.at(monster.prey);
  const float dx = player.x - monster.x;
  const float dz = player.z - monster.z;
  const Position prey = Terrain::Grounded(At(player));
  // Up to the boulder that the player stands on.
  const float distance =
      DistanceBetween(At(monster), terrain.Within(At(player))) -
      terrain.Inset(At(player));
  monster.yaw = std::atan2(dx, dz);
  const bool meets = terrain.Meets(At(monster), At(player));
  const bool high = High(player, terrain);
  // The monster stands still during the telegraph.
  for (const monsters::Skill& skill : monster.skills) {
    const bool reaches =
        high ? Shoots(skill, skill.range(), At(monster), At(player), terrain)
             : meets && distance <= skill.range();
    if (reaches && Uses(monster, skill.id()) &&
        !monster.cooldowns.contains(skill.id())) {
      monster.motion = Motion::kSkill;
      monster.casting = skill;
      monster.cast = std::chrono::nanoseconds::zero();
      monster.cast_x = monster.x;
      monster.cast_z = monster.z;
      monster.cast_storey = monster.storey;
      monster.cooldowns[skill.id()] =
          std::chrono::milliseconds(skill.cooldown_ms());
      return;
    }
  }
  if (meets && distance <= monster.reach) {
    monster.motion = Motion::kAttack;
    monster.swing = std::chrono::nanoseconds::zero();
    return;
  }
  const Position next = Ahead(monster, prey, terrain, paths, time);
  const float ahead_x = next.x - monster.x;
  const float ahead_z = next.z - monster.z;
  const float ahead = std::hypot(ahead_x, ahead_z);
  // Stop inside the reach, or rounding could leave it running in place.
  const float step = std::min(
      monster.run_speed * std::chrono::duration<float>(time).count(),
      next == prey && meets ? ahead - monster.reach * World::kCloseIn : ahead);
  if (ahead > 0.0f) {
    Position at = At(monster);
    Prowl(terrain, at, monster.x + ahead_x / ahead * step,
          monster.z + ahead_z / ahead * step, DeepestFor(monster, terrain));
    MoveTo(monster, at);
    monster.yaw = std::atan2(ahead_x, ahead_z);
  }
  monster.motion = Motion::kRun;
}

void Revive(Monster& monster, std::chrono::nanoseconds time,
            std::mt19937& random) {
  monster.respawn -= time;
  if (monster.respawn > std::chrono::nanoseconds::zero()) {
    return;
  }
  MoveTo(monster, HomeOf(monster));
  monster.way.clear();
  monster.health = monster.max_health;
  monster.phase = 0;
  monster.motion = Motion::kIdle;
  monster.threat.clear();
  monster.rest = RandomRest(random);
}

}  // namespace nanommo
