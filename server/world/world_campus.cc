#include <chrono>
#include <memory>
#include <utility>
#include <vector>

#include "common/content/campus.h"
#include "common/protocol/messages.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/world.h"

namespace nanommo {

std::vector<BattleKill> World::TakeBattleKills() {
  return std::exchange(battle_kills_, {});
}

void World::ResetField() {
  // Fresh ids, since a reused id would read as the same unit on the clients.
  field_ = std::make_unique<Field>();
  for (const campus::Point& point : content_->campus.points()) {
    Raise(point, 0);
  }
  entt::registry& units = field_->units();
  for (const campus::Tower& tower : content_->campus.towers()) {
    const auto kind = content_->monsters.kinds.find(tower.kind());
    if (kind == content_->monsters.kinds.end()) {
      continue;
    }
    const auto health = static_cast<int>(kind->second.max_health());
    const entt::entity unit = field_->Make(NextId());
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

void World::Raise(const campus::Point& point, uint32_t faction) {
  const auto kind = content_->monsters.kinds.find(
      faction == 0 ? point.warden() : point.guardian());
  if (kind == content_->monsters.kinds.end()) {
    return;
  }
  Monster boss = MonsterOf(kind->second, point.x(), point.z());
  boss.home_x = boss.x;
  boss.home_z = boss.z;
  boss.health = boss.max_health;
  boss.rest = RandomRest(random_);
  entt::registry& units = field_->units();
  const entt::entity unit = field_->Make(NextId());
  units.emplace<Monster>(unit, std::move(boss));
  units.emplace<Holds>(unit, point.id());
  units.emplace<Side>(unit, faction);
  units.emplace<Contest>(unit);
}

std::vector<Capture> World::TakeCaptures() {
  return std::exchange(captures_, {});
}

std::vector<Razing> World::TakeRazings() { return std::exchange(razings_, {}); }

void World::Settle(std::chrono::nanoseconds time) {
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
    const campus::Point* standard = PointOf(content_->campus, point);
    const auto taker = content_->factions.find(to);
    if (standard == nullptr || taker == content_->factions.end()) {
      continue;
    }
    // The event names the player of the faction with the most damage.
    uint32_t most = 0;
    int took = 0;
    for (const auto& [helper, threat] : boss.threat) {
      const auto found = players_.find(helper);
      if (found != players_.end() && found->second.faction == to &&
          threat > took) {
        most = helper;
        took = threat;
      }
    }
    if (most != 0) {
      Event& captured = Record(Event::Kind::kCapture, most, players_.at(most));
      captured.monster = boss.kind;
      captured.faction = to;
      captured.x = standard->x();
      captured.z = standard->z();
    }
    const auto held = content_->factions.find(from);
    Sentence taken;
    if (held == content_->factions.end()) {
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
    for (const auto& [id, player] : players_) {
      Tell(id, taken, protocol::CHANNEL_LAND);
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
    if (const campus::Point* standard = PointOf(content_->campus, point)) {
      Raise(*standard, faction);
    }
  }
}

void World::Raze() {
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
    const auto taker = content_->factions.find(to);
    const auto held = content_->factions.find(from);
    if (taker == content_->factions.end() || held == content_->factions.end()) {
      continue;
    }
    // The event names the last player of the faction to hit the tower.
    const auto struck = players_.find(contest.by_faction.at(to).player);
    if (struck != players_.end()) {
      Event& taken = Record(Event::Kind::kTower, struck->first, struck->second);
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
    for (const auto& [id, player] : players_) {
      Tell(id, said, protocol::CHANNEL_LAND);
    }
  }
}

void World::Mend(std::chrono::nanoseconds time) {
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

}  // namespace nanommo
