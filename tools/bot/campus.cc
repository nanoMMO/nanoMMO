#include "tools/bot/campus.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

#include "common/terrain/lands.h"
#include "tools/bot/factions.h"

namespace nanommo {

uint32_t FactionOf(const protocol::World& seen) {
  for (const protocol::Player& player : seen.players()) {
    if (player.id() == seen.you()) {
      return player.faction();
    }
  }
  return 0;
}

bool Calls(const protocol::Battle& battle) {
  return battle.left() > kLastMarch && battle.lobby() <= kOffToTheLobby &&
         (battle.lobby() == 0 || battle.lobby() > kLastMarch);
}

std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land) {
  if (seen.battle().left() <= kLastMarch || Lands()[land].battle) {
    return std::nullopt;
  }
  std::optional<Errand> march = Oath(content, FactionOf(seen), seen, land);
  if (march) {
    march->kind = Errand::Kind::kMarch;
  }
  return march;
}

std::optional<Place> Muster(const Content& content, const protocol::World& seen,
                            int land, float x, float z, int storey) {
  if (!Calls(seen.battle()) || Lands()[land].battle) {
    return std::nullopt;
  }
  constexpr int kTown = 0;
  const std::optional<Errand> herald =
      Oath(content, FactionOf(seen), {}, kTown);
  if (!herald || (land == kTown && storey == 0 &&
                  std::hypot(herald->x - x, herald->z - z) < kNearTheHerald)) {
    return std::nullopt;
  }
  return Place{.x = herald->x, .z = herald->z};
}

uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z, float within) {
  if (faction == 0) {
    return 0;
  }
  uint32_t nearest = 0;
  float best = within;
  for (const protocol::Player& player : seen.players()) {
    const float away = std::hypot(player.drawn_x() - x, player.drawn_z() - z);
    if (player.id() != seen.you() && player.faction() != 0 &&
        player.faction() != faction &&
        player.motion() != protocol::MOTION_DEAD && away <= best) {
      best = away;
      nearest = player.id();
    }
  }
  return nearest;
}

Place AroundTheLobby(const campus::Room& room, uint32_t number, float x,
                     float z, std::mt19937& random) {
  constexpr float kOffTheColumns = 2.0f;
  const float most = std::max(
      room.ring() - room.column_thickness() / 2.0f - kOffTheColumns, 0.0f);
  const float way = number % 2 == 0 ? 1.0f : -1.0f;
  const float angle = std::atan2(x, z) +
                      way * std::uniform_real_distribution(0.4f, 0.9f)(random);
  const float from_middle =
      most * std::uniform_real_distribution(0.3f, 1.0f)(random);
  return {.x = from_middle * std::sin(angle),
          .z = from_middle * std::cos(angle)};
}

uint32_t Held(uint32_t faction, const protocol::World& seen) {
  return static_cast<uint32_t>(std::ranges::count_if(
      seen.battle().points(), [faction](const auto& held) {
        return faction != 0 && held.second == faction;
      }));
}

uint32_t NearestTower(const Content& content, uint32_t faction,
                      const protocol::World& seen, float x, float z,
                      float within) {
  uint32_t nearest = 0;
  float best = within;
  for (const protocol::Monster& monster : seen.monsters()) {
    const auto kind = content.monsters.kinds.find(monster.kind());
    const float away = std::hypot(monster.drawn_x() - x, monster.drawn_z() - z);
    if (kind != content.monsters.kinds.end() && kind->second.look().tower() &&
        monster.faction() != faction &&
        monster.motion() != protocol::MOTION_DEAD && away < best) {
      best = away;
      nearest = monster.id();
    }
  }
  return nearest;
}

namespace {

// The base with the fewest towers left, or the next one after the faction's of
// those with as few. The whole faction comes to the same one, since a tower
// outlasts the few bots that come alone.
std::optional<Place> BaseToStorm(const Content& content, uint32_t faction,
                                 const protocol::World& seen) {
  const auto& bases = content.campus.bases();
  const auto own = std::ranges::find(bases, faction, &campus::Base::faction);
  const auto start = own - bases.begin();
  std::optional<Place> weakest;
  uint32_t fewest = 0;
  for (int k = 1; k < bases.size(); ++k) {
    const campus::Base& base = bases[(start + k) % bases.size()];
    const auto standing = seen.battle().towers().find(base.faction());
    if (standing != seen.battle().towers().end() && standing->second > 0 &&
        (!weakest || standing->second < fewest)) {
      weakest = Place{.x = base.x(), .z = base.z()};
      fewest = standing->second;
    }
  }
  return weakest;
}

}  // namespace

std::optional<Ground> NextGround(const Content& content, uint32_t faction,
                                 const protocol::World& seen, uint32_t number) {
  const std::optional<Place> home = BaseOf(content.campus, faction);
  if (!home) {
    return std::nullopt;
  }
  // Independent of the faction and of Defends(), which go by number too.
  const std::size_t turn =
      number / (2 * std::max<std::size_t>(content.factions.size(), 1));
  if (Held(faction, seen) >= kStorm) {
    if (const auto base = BaseToStorm(content, faction, seen)) {
      return Ground{.at = *base, .storm = true};
    }
  }
  std::vector<Place> standards;
  for (const campus::Point& point : content.campus.points()) {
    const auto held = seen.battle().points().find(point.id());
    if (held == seen.battle().points().end() || held->second != faction) {
      standards.push_back({.x = point.x(), .z = point.z()});
    }
  }
  if (standards.empty()) {
    return std::nullopt;
  }
  std::ranges::stable_sort(standards, {}, [&home](const Place& at) {
    return std::hypot(at.x - home->x, at.z - home->z);
  });
  // The one across the field is left to the others until it's the last.
  return Ground{
      .at = standards[turn % std::min<std::size_t>(standards.size(), 3)]};
}

uint32_t Objective(const Content& content, uint32_t faction,
                   const protocol::World& seen, const Ground& ground, float x,
                   float z) {
  if (ground.storm) {
    return std::hypot(ground.at.x - x, ground.at.z - z) < kAtABase
               ? NearestTower(content, faction, seen, x, z, kAtABase)
               : 0;
  }
  uint32_t boss = 0;
  float best = kAtAStandard;
  for (const protocol::Monster& monster : seen.monsters()) {
    const float away = std::hypot(monster.drawn_x() - ground.at.x,
                                  monster.drawn_z() - ground.at.z);
    if (monster.phase() != 0 && monster.faction() != faction &&
        monster.motion() != protocol::MOTION_DEAD && away < best) {
      best = away;
      boss = monster.id();
    }
  }
  return boss;
}

}  // namespace nanommo
