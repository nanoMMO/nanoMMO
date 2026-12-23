#ifndef NANOMMO_COMMON_CONTENT_WEAPONS_H_
#define NANOMMO_COMMON_CONTENT_WEAPONS_H_

#include "absl/status/status.h"

#include "common/content/items.pb.h"

namespace nanommo {

/// Fills in the defaults of a plain weapon.
items::Sword Filled(const items::Sword& sword);
items::Polearm Filled(const items::Polearm& polearm);
items::Axe Filled(const items::Axe& axe);
items::Mace Filled(const items::Mace& mace);
items::Staff Filled(const items::Staff& staff);

/// Meters. Head of a mace or gem of a staff, including the collar.
float HeadHeight(const items::Mace& mace);
float HeadHeight(const items::Staff& staff);

/// Rejects values that break the mesh, such as a size of 0.
absl::Status CheckWeaponLook(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WEAPONS_H_
