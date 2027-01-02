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

// Meters from the middle of a camp to the homes, which lie 8.7 m apart. That is
// past the leash of most kinds, and one or two of them come for a player.
constexpr std::array<std::pair<float, float>, 3> kCampLayout = {{
    {0.0f, -5.0f},
    {-4.33f, 2.5f},
    {4.33f, 2.5f},
}};

// Repath interval while chasing around obstacles.
constexpr std::chrono::milliseconds kWayAgain{600};

// Meters. The least a hurt monster chases, past the range of most skills.
constexpr float kShortestChase = 14.0f;

// Meters. A path corner this close counts as reached.
constexpr float kTurnReach = 0.35f;

// Meters. Within this of a castle or a bridge a monster looks for a path.
constexpr float kDetour = 40.0f;

// Whether a home there is too close to the town wall or to one of the gates.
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
void PickTarget(Monster& monster, const WorldGround& ground,
                std::mt19937& random) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const float angle = 2.0f * std::numbers::pi_v<float> * unit(random);
  const float distance = monster.wander * std::sqrt(unit(random));
  const Position target =
      ground.Inside(monster.home_x + distance * std::sin(angle),
                    monster.home_z + distance * std::cos(angle));
  monster.target_x = target.x;
  monster.target_z = target.z;
}

// The target, or near floors above the ground the next corner of the path to
// it.
Position Ahead(Monster& monster, Position to, const WorldGround& ground,
               Paths* paths, std::chrono::nanoseconds time) {
  const auto near = [&](const Terrain& tile) {
    return tile.storeys() != nullptr &&
           tile.storeys()->Near(monster.x.metres(), monster.z.metres(),
                                to.x.metres(), to.z.metres(), kDetour);
  };
  if (paths == nullptr ||
      (!near(ground.At(At(monster))) && !near(ground.At(to))) ||
      paths->Straight(ground, At(monster), to)) {
    monster.way.clear();
    monster.way_left = std::chrono::nanoseconds::zero();
    return to;
  }
  monster.way_left -= time;
  if (monster.way_left <= std::chrono::nanoseconds::zero()) {
    monster.way = paths->Route(ground, At(monster), to);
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
void GoHome(Monster& monster, const WorldGround& ground,
            std::chrono::nanoseconds time, std::mt19937& random, Paths* paths) {
  const Position home = HomeOf(monster);
  const Position next = Ahead(monster, home, ground, paths, time);
  const float dx = next.x - monster.x;
  const float dz = next.z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float step =
      monster.run_speed * std::chrono::duration<float>(time).count();
  const Position from = At(monster);
  Position at = from;
  if (distance > step) {
    Hurry(monster, ground, at, from.x + dx / distance * step,
          from.z + dz / distance * step);
    MoveTo(monster, at);
    monster.yaw = std::atan2(dx, dz);
    monster.motion = Motion::kRun;
  }
  if ((distance <= step && next == home) || at == from) {
    MoveTo(monster, home);
    monster.evading = false;
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(monster, random);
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
          .girth = fight.girth(),
          .accuracy = fight.accuracy(),
          .dodge = fight.dodge(),
          .sight = fight.sight(),
          .leash = fight.leash(),
          .wander = fight.wander(),
          .swims = fight.swims(),
          .peaceful = kind.peaceful(),
          .walk_speed = fight.walk_speed() > 0.0f ? fight.walk_speed()
                                                  : World::kWalkSpeed,
          .run_speed =
              fight.run_speed() > 0.0f ? fight.run_speed() : World::kRunSpeed,
          .turn_rate = fight.turn() * std::numbers::pi_v<float> / 180.0f,
          .longest_rest = fight.rest_ms() > 0
                              ? std::chrono::milliseconds(fight.rest_ms())
                              : kLongestRest,
          .skills = {kind.skills().begin(), kind.skills().end()},
          .phases = {kind.phases().begin(), kind.phases().end()},
          .respawn_time = kind.respawn_ms() > 0
                              ? std::chrono::milliseconds(kind.respawn_ms())
                              : World::kRespawnTime};
}

std::vector<Home> HomesIn(const Terrain& terrain, int land,
                          const Content& content) {
  const MonsterTable& table = content.monsters;
  std::vector<Home> found;
  std::vector<Place> homes;
  for (const monsters::Spawn& spawn : table.spawns) {
    if (LandNamed(spawn.land()) == land) {
      const Place at = terrain.InWorld({.x = spawn.x(), .z = spawn.z()});
      if (spawn.storey() == 0) {
        homes.push_back(at);
      }
      found.push_back({.kind = spawn.kind(),
                       .at = {.x = at.x, .z = at.z, .storey = spawn.storey()}});
    }
  }
  for (const auto& [id, quest] : content.quests) {
    for (const quests::Visit& visit : quest.visit()) {
      if (LandNamed(visit.land()) == land) {
        homes.push_back(terrain.InWorld({.x = visit.x(), .z = visit.z()}));
      }
    }
  }
  // Interleave the kinds over one list, since Camps() doesn't know them.
  std::vector<std::pair<float, std::uint32_t>> deal;
  for (const monsters::Camps& camps : table.camps) {
    if (LandNamed(camps.land()) != land) {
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
  const std::vector<std::pair<float, float>> places =
      Camps(terrain, static_cast<int>(deal.size()), homes);
  for (std::size_t i = 0; i < places.size(); ++i) {
    const auto& [camp_x, camp_z] = places[i];
    for (const auto& [x, z] : kCampLayout) {
      if (terrain.Walkable(camp_x + x, camp_z + z) &&
          !terrain.Guarded(camp_x + x, camp_z + z)) {
        found.push_back(
            {.kind = deal[i].second, .at = {.x = camp_x + x, .z = camp_z + z}});
      }
    }
  }
  return found;
}

void SpawnMonsters(World& world, int land, const Content& content) {
  for (const auto& [kind, at] :
       HomesIn(world.ground().Of(land), land, content)) {
    world.Spawn(
        MonsterOf(content.monsters.kinds.at(kind), at.x, at.z, at.storey));
  }
}

std::vector<std::pair<float, float>> Camps(const Terrain& terrain, int count,
                                           const std::vector<Place>& homes) {
  std::mt19937 random(terrain.seed());
  std::uniform_real_distribution<float> place(-terrain.edge(), terrain.edge());
  std::vector<std::pair<float, float>> camps;
  const auto by_the_town = [&terrain](float x, float z) {
    return std::ranges::any_of(kCampLayout, [&](const auto& home) {
      return ByTheTown(terrain, x + home.first, z + home.second);
    });
  };
  const auto by_a_pool = [&terrain](float x, float z) {
    return std::ranges::any_of(terrain.basins(), [x, z](const Basin& pool) {
      return std::hypot(x - pool.x, z - pool.z) < pool.radius + kHomeFromAPool;
    });
  };
  const auto spaced = [&camps, &homes](float x, float z) {
    const auto crowds = [x, z](float other_x, float other_z) {
      return std::hypot(other_x - x, other_z - z) < kCampSpacing;
    };
    return std::ranges::none_of(camps,
                                [&crowds](const auto& camp) {
                                  return crowds(camp.first, camp.second);
                                }) &&
           std::ranges::none_of(homes, [&crowds](const Place& home) {
             return crowds(home.x, home.z);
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
        terrain.FromNeckRoads(x, z) >= kHomeFromARoad && !by_the_town(x, z) &&
        !by_a_pool(x, z) && spaced(x, z)) {
      camps.emplace_back(x, z);
    }
  }
  return camps;
}

std::chrono::nanoseconds RandomRest(const Monster& monster,
                                    std::mt19937& random) {
  std::uniform_int_distribution<int> ms(monster.longest_rest.count() / 3,
                                        monster.longest_rest.count());
  return std::chrono::milliseconds(ms(random));
}

float RoomOf(const Monster& monster) {
  static constexpr float kShareOfReach = 0.7f;
  return monster.reach * kShareOfReach;
}

float StopsAt(const Monster& monster) {
  return std::max(monster.reach * World::kCloseIn, monster.girth);
}

float DeepestFor(const Monster& monster, const Terrain& terrain) {
  if (monster.swims) {
    return Terrain::kAnyDepth;
  }
  const IslandShape& shape = terrain.shape();
  return shape.liquid.lava() ? shape.wading
                             : std::max(shape.wading, shape.liquid.floats);
}

void Hurry(const Monster& monster, const WorldGround& ground, Position& at,
           Coordinate to_x, Coordinate to_z) {
  Prowl(ground, at, to_x, to_z,
        DeepestFor(monster, ground.At(to_x.metres(), to_z.metres())));
}

namespace {

// On wings, and too high for melee.
bool High(const Player& player, const WorldGround& ground) {
  const Position at = At(player);
  return player.air.wings && Terrain::Aloft(ground.At(at).Within(at));
}

}  // namespace

bool Shoots(const monsters::Skill& skill, float reach, Position from,
            Position at, const WorldGround& ground) {
  return skill.low() <= 0.0f && DistanceBetween(from, at) <= reach &&
         ground.Sees(from, at);
}

bool OutOfReach(const Monster& monster, const Player& player,
                const WorldGround& ground) {
  const Position from = At(monster);
  const Position at = At(player);
  const Terrain& tile = ground.At(at);
  if (High(player, ground)) {
    return std::ranges::none_of(
        monster.skills, [&](const monsters::Skill& skill) {
          return Uses(monster, skill.id()) &&
                 Shoots(skill, skill.range(), from, at, ground);
        });
  }
  // Nobody walks between an island in the sky and the land below it.
  if (ground.At(from).OnSkyIsland(from) != tile.OnSkyIsland(at)) {
    return true;
  }
  if (at.storey != 0 || tile.Height(at.x.metres(), at.z.metres()) >=
                            Terrain::kSeaLevel - DeepestFor(monster, tile)) {
    return false;
  }
  float reach = monster.reach;
  for (const monsters::Skill& skill : monster.skills) {
    reach = std::max(reach, Uses(monster, skill.id()) ? skill.range() : 0.0f);
  }
  return DistanceBetween(from, tile.Within(at)) > reach ||
         !ground.Meets(from, at);
}

// Whether a step brings the monster onto a player that it isn't on already.
bool TreadsOn(const Monster& monster, Position to, const IdMap<Player>& players,
              const std::vector<uint32_t>& around) {
  return std::ranges::any_of(around, [&](uint32_t id) {
    const auto found = players.find(id);
    if (found == players.end() || found->second.Unnoticed() ||
        found->second.motion == Motion::kDead ||
        found->second.storey != to.storey) {
      return false;
    }
    const Position at = At(found->second);
    const float after = DistanceBetween(to, at);
    return after < RoomOf(monster) && after < DistanceBetween(At(monster), at);
  });
}

namespace {

// Turns toward `yaw` at the monster's rate, and returns whether it faces there.
bool TurnTo(Monster& monster, float yaw, float seconds) {
  const float most = monster.turn_rate * seconds;
  const float off =
      std::remainder(yaw - monster.yaw, 2.0f * std::numbers::pi_v<float>);
  if (most <= 0.0f || std::abs(off) <= most) {
    monster.yaw = yaw;
    return true;
  }
  monster.yaw = std::remainder(monster.yaw + std::copysign(most, off),
                               2.0f * std::numbers::pi_v<float>);
  return false;
}

}  // namespace

// One with a turn_rate walks along arcs of `radius`. It could circle a place
// inside of that, and is there once it's that near.
void Wander(Monster& monster, const IdMap<Player>& players,
            const std::vector<uint32_t>& around, const WorldGround& ground,
            std::chrono::nanoseconds time, std::mt19937& random) {
  if (monster.motion == Motion::kIdle) {
    monster.rest -= time;
    if (monster.rest > std::chrono::nanoseconds::zero()) {
      return;
    }
    PickTarget(monster, ground, random);
    monster.motion = Motion::kWalk;
  }

  const float dx = monster.target_x - monster.x;
  const float dz = monster.target_z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float seconds = std::chrono::duration<float>(time).count();
  const float step = monster.walk_speed * seconds;
  const float radius =
      monster.turn_rate > 0.0f ? monster.walk_speed / monster.turn_rate : 0.0f;
  const bool there = distance <= std::max(step, radius);
  bool faces = true;
  const Position from = At(monster);
  // Out of the water it hunted in, and no deeper.
  const Terrain& tile = ground.At(from);
  const float deepest = monster.swims
                            ? Terrain::kAnyDepth
                            : std::max(tile.shape().wading, tile.Depth(from));
  Position at = from;
  if (distance <= step) {
    Prowl(ground, at, monster.target_x, monster.target_z, deepest);
  } else if (!there) {
    faces = TurnTo(monster, std::atan2(dx, dz), seconds);
    Prowl(ground, at, from.x + step * std::sin(monster.yaw),
          from.z + step * std::cos(monster.yaw), deepest);
  }
  // Wandering stays on one storey.
  if (at.storey != from.storey || TreadsOn(monster, at, players, around)) {
    at = from;
  }
  MoveTo(monster, at);
  // One that is held up still turns to the way ahead.
  if (there || (at == from && faces)) {
    monster.motion = Motion::kIdle;
    monster.rest = RandomRest(monster, random);
  }
}

// A step along `march`, which ends early where the monster is stuck.
void March(Monster& monster, const WorldGround& ground,
           std::chrono::nanoseconds time) {
  const Position to = monster.march.front();
  const float dx = to.x - monster.x;
  const float dz = to.z - monster.z;
  const float distance = std::hypot(dx, dz);
  const float step = std::min(
      monster.run_speed * std::chrono::duration<float>(time).count(), distance);
  const Position from = At(monster);
  Position at = from;
  if (distance > 0.0f) {
    Hurry(monster, ground, at, from.x + dx / distance * step,
          from.z + dz / distance * step);
    MoveTo(monster, at);
    monster.yaw = std::atan2(dx, dz);
    monster.motion = Motion::kRun;
  }
  if (at == from) {
    monster.march.clear();
    monster.motion = Motion::kIdle;
  } else if (std::hypot(to.x - at.x, to.z - at.z) < kTurnReach) {
    monster.march.erase(monster.march.begin());
  }
  monster.home_x = monster.x;
  monster.home_z = monster.z;
  monster.home_storey = monster.storey;
}

float ChaseOf(const Monster& monster) {
  return monster.boss()
             ? monster.leash
             : std::max(monster.leash + monster.wander, kShortestChase);
}

uint32_t Spot(const Monster& monster, const IdMap<Player>& players,
              const std::vector<uint32_t>& around, const WorldGround& ground) {
  if (monster.peaceful) {
    return 0;
  }
  const auto within = [&](const Player& player, float reach) {
    return !player.Unnoticed() && player.motion != Motion::kDead &&
           std::hypot(player.x - monster.home_x, player.z - monster.home_z) <=
               reach &&
           !OutOfReach(monster, player, ground);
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
        (High(player, ground) || ground.Meets(At(monster), At(player)))) {
      nearest = id;
      closest = away;
    }
  }
  return nearest;
}

void Hunt(Monster& monster, const IdMap<Player>& players,
          const std::vector<uint32_t>& around, const WorldGround& ground,
          std::chrono::nanoseconds time, std::mt19937& random, Paths* paths) {
  if (monster.evading) {
    GoHome(monster, ground, time, random, paths);
    return;
  }
  monster.prey = Spot(monster, players, around, ground);
  // No attacker is left in reach. Bosses heal and walk home, and so do others
  // from an attacker in deep water or on wings, who could come back for more.
  if (!monster.threat.empty() && !monster.threat.contains(monster.prey)) {
    const bool escaped =
        std::ranges::any_of(monster.threat, [&](const auto& hit) {
          const auto player = players.find(hit.first);
          return player != players.end() &&
                 OutOfReach(monster, player->second, ground);
        });
    monster.threat.clear();
    if (monster.prey == 0) {
      monster.motion = Motion::kIdle;
      monster.rest = RandomRest(monster, random);
    }
    if (monster.boss() || escaped) {
      monster.evading = true;
      monster.health = monster.max_health;
      monster.phase = 0;
      monster.prey = 0;
      GoHome(monster, ground, time, random, paths);
      return;
    }
  }
  if (monster.prey == 0 && !monster.march.empty()) {
    March(monster, ground, time);
    return;
  }
  if (monster.prey == 0) {
    if (monster.motion == Motion::kRun) {
      monster.motion = Motion::kIdle;
      monster.rest = RandomRest(monster, random);
    }
    Wander(monster, players, around, ground, time, random);
    return;
  }

  const Player& player = players.at(monster.prey);
  const float dx = player.x - monster.x;
  const float dz = player.z - monster.z;
  const Position prey = Terrain::Grounded(At(player));
  // Up to the boulder that the player stands on.
  const Terrain& tile = ground.At(At(player));
  const float distance = DistanceBetween(At(monster), tile.Within(At(player))) -
                         tile.Inset(At(player));
  monster.yaw = std::atan2(dx, dz);
  const bool meets = ground.Meets(At(monster), At(player));
  const bool high = High(player, ground);
  // The monster stands still during the telegraph.
  for (const monsters::Skill& skill : monster.skills) {
    const bool reaches =
        high ? Shoots(skill, skill.range(), At(monster), At(player), ground)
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
  const Position next = Ahead(monster, prey, ground, paths, time);
  const float ahead_x = next.x - monster.x;
  const float ahead_z = next.z - monster.z;
  const float ahead = std::hypot(ahead_x, ahead_z);
  // Stop inside the reach, or rounding could leave it running in place.
  const float step =
      std::min(monster.run_speed * std::chrono::duration<float>(time).count(),
               next == prey && meets ? ahead - StopsAt(monster) : ahead);
  if (ahead > 0.0f) {
    Position at = At(monster);
    Hurry(monster, ground, at, monster.x + ahead_x / ahead * step,
          monster.z + ahead_z / ahead * step);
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
  monster.rest = RandomRest(monster, random);
}

}  // namespace nanommo
