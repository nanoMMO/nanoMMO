#include "server/field.h"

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
