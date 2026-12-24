#include "server/world/battlefield.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "common/content/campus.h"
#include "common/protocol/messages.h"
#include "server/world/field.h"
#include "server/world/monsters.h"

namespace nanommo {

Battlefield::Battlefield(Scene& scene) : scene_(scene) {}

Battlefield::~Battlefield() = default;

void Battlefield::Reset() {
  // Fresh ids, since a reused id would read as the same unit on the clients.
  field_ = std::make_unique<Field>();
  for (const campus::Point& point : scene_.content().campus.points()) {
    Raise(point, 0);
  }
  entt::registry& units = field_->units();
  for (const campus::Tower& tower : scene_.content().campus.towers()) {
    const auto kind = scene_.content().monsters.kinds.find(tower.kind());
    if (kind == scene_.content().monsters.kinds.end()) {
      continue;
    }
    const auto health = static_cast<int>(kind->second.max_health());
    const entt::entity unit = field_->Make(scene_.NextUnit());
    units.emplace<Tower>(unit,
                         Tower{.kind = tower.kind(),
                               .level = static_cast<int>(kind->second.level()),
                               .x = tower.x(),
                               .z = tower.z(),
                               .health = health,
                               .max_health = health});
    units.emplace<Side>(unit, tower.faction());
    units.emplace<Contest>(unit);
  }
}

void Battlefield::Settle(std::chrono::nanoseconds time) {
  SettleStandards(time);
  Raze();
}

std::vector<TowerHit> Battlefield::Defend(std::chrono::nanoseconds time) {
  std::vector<TowerHit> hits;
  const auto defend = [&](Tower& tower, const Side& side) {
    const auto kind = scene_.content().monsters.kinds.find(tower.kind);
    if (kind == scene_.content().monsters.kinds.end() ||
        kind->second.fight().swing_ms() == 0) {
      return;
    }
    const monsters::Fight& fight = kind->second.fight();
    const Position at{.x = tower.x, .z = tower.z};
    const auto reaches = [&](uint32_t id) {
      const auto player = scene_.players().find(id);
      return player != scene_.players().end() &&
             player->second.motion != Motion::kDead &&
             Fights(side.faction, player->second.faction) &&
             scene_.Reaches(at, At(player->second), fight.reach());
    };
    for (auto& [id, left] : tower.attackers) {
      left -= time;
    }
    std::erase_if(tower.attackers, [](const auto& attacker) {
      return attacker.second <= std::chrono::nanoseconds::zero();
    });
    if (tower.target != 0) {
      const std::chrono::milliseconds hit(fight.hit_ms());
      const bool flies = tower.into < hit;
      tower.into += time;
      if (flies && tower.into >= hit && reaches(tower.target)) {
        hits.push_back({.player = tower.target,
                         .kind = tower.kind,
                         .damage = static_cast<int>(fight.damage())});
      }
      if (tower.into < std::chrono::milliseconds(fight.swing_ms())) {
        return;
      }
      tower.target = 0;
    }
    std::vector<uint32_t> near;
    for (const auto& [id, left] : tower.attackers) {
      if (reaches(id)) {
        near.push_back(id);
      }
    }
    if (near.empty()) {
      return;
    }
    tower.target = near[std::uniform_int_distribution<std::size_t>(
        0, near.size() - 1)(scene_.rng())];
    tower.into = {};
    const Player& target = scene_.players().at(tower.target);
    tower.yaw = std::atan2(target.x - tower.x, target.z - tower.z);
  };
  field_->units()
      .view<Tower, const Side>(entt::exclude<Razed>)
      .each(defend);
  return hits;
}

void Battlefield::Mend(std::chrono::nanoseconds time) {
  field_->units()
      .view<Tower, Contest>(entt::exclude<Razed>)
      .each([time](Tower& tower, Contest& contest) {
        tower.quiet += time;
        if (tower.quiet >= Field::kMends && tower.health < tower.max_health) {
          tower.health = tower.max_health;
          contest.by_faction.clear();
        }
      });
}

void Battlefield::SettleStandards(std::chrono::nanoseconds time) {
  entt::registry& units = field_->units();
  std::vector<entt::entity> fell;
  units.view<const Monster>(entt::exclude<Fallen>)
      .each([&](entt::entity unit, const Monster& boss) {
        if (boss.motion == Motion::kDead) {
          fell.push_back(unit);
        }
      });
  for (const entt::entity unit : fell) {
    const Monster& boss = units.get<Monster>(unit);
    const uint32_t point = units.get<Holds>(unit).point;
    const uint32_t from = field_->Holder(point);
    const uint32_t to = Taker(units.get<Contest>(unit));
    units.emplace<Fallen>(unit, to);
    if (to == 0) {
      continue;
    }
    field_->Hold(point, to);
    field_->Score(to, Field::kStandardScore);
    captures_.push_back({.point = point, .from = from, .to = to});
    const campus::Point* standard = PointOf(scene_.content().campus, point);
    const auto taker = scene_.content().factions.find(to);
    if (standard == nullptr || taker == scene_.content().factions.end()) {
      continue;
    }
    // The event names the player of the faction with the most damage.
    uint32_t most = 0;
    int took = 0;
    for (const auto& [helper, threat] : boss.threat) {
      const auto found = scene_.players().find(helper);
      if (found != scene_.players().end() && found->second.faction == to &&
          threat > took) {
        most = helper;
        took = threat;
      }
    }
    if (most != 0) {
      Event& captured =
          scene_.Record(Event::Kind::kCapture, most, scene_.players().at(most));
      captured.monster = boss.kind;
      captured.faction = to;
      captured.x = standard->x();
      captured.z = standard->z();
    }
    const auto held = scene_.content().factions.find(from);
    Sentence taken;
    if (held == scene_.content().factions.end()) {
      // Translators: $0 is the faction that took it, as "Concordia", and $1
      // a standard in Campus Martius, as "Eagle".
      taken = Msg("$0 has taken the $1.", Of(taker->second), Of(*standard));
    } else {
      // Translators: $0 is the faction that took it, as "Fortuna", $1 a
      // standard in Campus Martius, as "Eagle", and $2 the faction that held
      // it, as "Concordia".
      taken = Msg("$0 has taken the $1 from $2.", Of(taker->second),
                  Of(*standard), Of(held->second));
    }
    for (const auto& [id, player] : scene_.players()) {
      scene_.Tell(id, taken, protocol::CHANNEL_LAND);
    }
  }
  std::vector<entt::entity> lain;
  units.view<Fallen>().each([&](entt::entity unit, Fallen& fallen) {
    fallen.lain += time;
    if (fallen.lain >= Field::kLies) {
      lain.push_back(unit);
    }
  });
  for (const entt::entity unit : lain) {
    const uint32_t point = units.get<Holds>(unit).point;
    const uint32_t faction = units.get<Fallen>(unit).faction;
    field_->Destroy(unit);
    if (const campus::Point* standard =
            PointOf(scene_.content().campus, point)) {
      Raise(*standard, faction);
    }
  }
}

void Battlefield::Raze() {
  entt::registry& units = field_->units();
  std::vector<entt::entity> fell;
  units.view<const Tower>(entt::exclude<Razed>)
      .each([&](entt::entity unit, const Tower& tower) {
        if (tower.health <= 0) {
          fell.push_back(unit);
        }
      });
  for (const entt::entity unit : fell) {
    units.emplace<Razed>(unit);
    const Tower& tower = units.get<Tower>(unit);
    const uint32_t from = units.get<Side>(unit).faction;
    const Contest& contest = units.get<Contest>(unit);
    const uint32_t to = Taker(contest);
    const bool last = field_->Standing()[from] == 0;
    razings_.push_back({.from = from, .to = to, .last = last});
    if (to != 0) {
      field_->Score(to, Field::kTowerScore + (last ? Field::kBaseScore : 0));
    }
    const auto taker = scene_.content().factions.find(to);
    const auto held = scene_.content().factions.find(from);
    if (taker == scene_.content().factions.end() ||
        held == scene_.content().factions.end()) {
      continue;
    }
    // The event names the last player of the faction to hit the tower.
    const auto struck = scene_.players().find(contest.by_faction.at(to).player);
    if (struck != scene_.players().end()) {
      Event& taken =
          scene_.Record(Event::Kind::kTower, struck->first, struck->second);
      taken.monster = tower.kind;
      taken.faction = to;
      taken.x = tower.x;
      taken.z = tower.z;
    }
    Sentence said;
    if (last) {
      // Translators: $0 is the faction that took it, as "Fortuna", and $1 the
      // faction whose base it was the last of, as "Concordia".
      said = Msg("$0 has taken the last tower of $1.", Of(taker->second),
                 Of(held->second));
    } else {
      // Translators: $0 is the faction that took it, as "Fortuna", and $1 the
      // faction whose base it stood by, as "Concordia".
      said = Msg("$0 has taken a tower of $1.", Of(taker->second),
                 Of(held->second));
    }
    for (const auto& [id, player] : scene_.players()) {
      scene_.Tell(id, said, protocol::CHANNEL_LAND);
    }
  }
}

void Battlefield::Raise(const campus::Point& point, uint32_t faction) {
  const auto kind = scene_.content().monsters.kinds.find(
      faction == 0 ? point.warden() : point.guardian());
  if (kind == scene_.content().monsters.kinds.end()) {
    return;
  }
  Monster boss = MonsterOf(kind->second, point.x(), point.z());
  boss.home_x = boss.x;
  boss.home_z = boss.z;
  boss.health = boss.max_health;
  boss.rest = RandomRest(scene_.rng());
  entt::registry& units = field_->units();
  const entt::entity unit = field_->Make(scene_.NextUnit());
  units.emplace<Monster>(unit, std::move(boss));
  units.emplace<Holds>(unit, point.id());
  units.emplace<Side>(unit, faction);
  units.emplace<Contest>(unit);
}

}  // namespace nanommo
