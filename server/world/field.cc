#include "server/world/field.h"

#include <cstdint>
#include <map>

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
  sent.set_x(tower.x);
  sent.set_z(tower.z);
  sent.set_motion(razed ? protocol::MOTION_DEAD : protocol::MOTION_IDLE);
  sent.set_level(static_cast<uint32_t>(tower.level));
  sent.set_health(static_cast<uint32_t>(tower.health));
  sent.set_max_health(static_cast<uint32_t>(tower.max_health));
  return sent;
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
