#ifndef NANOMMO_SERVER_FIELD_H_
#define NANOMMO_SERVER_FIELD_H_

#include <cstdint>

#include "absl/container/flat_hash_map.h"
#include "entt/entity/registry.hpp"

namespace nanommo {

// Campus Martius's field: the bosses at its standards, as entities, each made
// of the components it needs, beside the world's players and monsters. A
// warden is a Monster, the boss its kind makes, as a component, with the
// standard it Holds and the id the clients know it by. Nothing of a unit
// goes to the clients but its id, as a monster's.

/// The id the clients know a unit by, which is from the world's monsters' ids,
/// so that it goes to them as a monster, and is none of theirs.
struct Unit {
  uint32_t id = 0;
};

/// The standard a unit holds, by its id in the campus file.
struct Holds {
  uint32_t point = 0;
};

/// The field's units, as EnTT entities in a registry of their own, and each
/// one's entity by the id the clients know it by.
class Field {
 public:
  entt::registry& units() { return units_; }
  const entt::registry& units() const { return units_; }

  /// A new unit, which the clients will know by the id.
  entt::entity Make(uint32_t id);

  /// The unit the clients know by the id, or entt::null.
  entt::entity Find(uint32_t id) const;

 private:
  entt::registry units_;
  absl::flat_hash_map<uint32_t, entt::entity> by_id_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_FIELD_H_
