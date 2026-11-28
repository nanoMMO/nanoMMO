#include "server/field.h"

#include <cstdint>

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

}  // namespace nanommo
