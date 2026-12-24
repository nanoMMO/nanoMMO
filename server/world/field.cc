#include "server/world/field.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>

#include "common/protocol/positions.h"

namespace nanommo {

entt::entity Field::Make(uint32_t id) {
  const entt::entity unit = units_.create();
  units_.emplace<Unit>(unit, id);
  by_id_[id] = unit;
  return unit;
}

entt::entity Field::Find(uint32_t id) const {
  const auto found = by_id_.find(id);
  return found != by_id_.end() ? found->second : entt::null;
}

void Field::Destroy(entt::entity unit) {
  by_id_.erase(units_.get<Unit>(unit).id);
  units_.destroy(unit);
}

uint32_t Field::Holder(uint32_t point) const {
  const auto found = holders_.find(point);
  return found != holders_.end() ? found->second : 0;
}

std::map<uint32_t, uint32_t> Field::Standing() const {
  std::map<uint32_t, uint32_t> standing;
  units_.view<const Tower, const Side>().each(
      [&](entt::entity unit, const Tower&, const Side& side) {
        standing[side.faction] += units_.all_of<Razed>(unit) ? 0 : 1;
      });
  return standing;
}

protocol::Monster ToProtocol(uint32_t id, const Tower& tower, bool razed) {
  protocol::Monster sent;
  sent.set_id(id);
  sent.set_kind(tower.kind);
  Put(sent, {.x = tower.x, .z = tower.z});
  sent.set_yaw(tower.yaw);
  sent.set_motion(razed               ? protocol::MOTION_DEAD
                  : tower.target != 0 ? protocol::MOTION_ATTACK
                                      : protocol::MOTION_IDLE);
  sent.set_target(razed ? 0 : tower.target);
  sent.set_level(static_cast<uint32_t>(tower.level));
  sent.set_health(static_cast<uint32_t>(tower.health));
  sent.set_max_health(static_cast<uint32_t>(tower.max_health));
  return sent;
}

Built RoomOf(const campus::Room& room) {
  Built built;
  if (room.sides() < 3) {
    return built;
  }
  constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
  const float side = kTurn / static_cast<float>(room.sides());
  const auto corner = [&room, side](uint32_t i) {
    const float angle = side * (static_cast<float>(i) + 0.5f);
    return Place{.x = room.size() * std::sin(angle),
                 .z = room.size() * std::cos(angle)};
  };
  for (uint32_t i = 0; i < room.sides(); ++i) {
    built.walls.push_back({.from = corner(i),
                           .to = corner(i + 1),
                           .thickness = room.wall_thickness()});
  }
  for (uint32_t i = 0; i < room.columns(); ++i) {
    const float angle =
        kTurn * static_cast<float>(i) / static_cast<float>(room.columns());
    built.columns.push_back({.at = {.x = room.ring() * std::sin(angle),
                                    .z = room.ring() * std::cos(angle)},
                             .radius = room.column_thickness() / 2.0f});
  }
  return built;
}

uint32_t Taker(const Contest& contest) {
  uint32_t taker = 0;
  Taken most;
  for (const auto& [faction, taken] : contest.by_faction) {
    if (taken.health > most.health ||
        (taken.health == most.health && taken.last > most.last)) {
      taker = faction;
      most = taken;
    }
  }
  return taker;
}

}  // namespace nanommo
