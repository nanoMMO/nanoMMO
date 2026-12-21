#ifndef NANOMMO_COMMON_CONTENT_WEAPONS_H_
#define NANOMMO_COMMON_CONTENT_WEAPONS_H_

#include "absl/status/status.h"

#include "common/content/items.pb.h"

namespace nanommo {

/// The look with a plain weapon's values in the parts it leaves out.
items::Polearm Filled(const items::Polearm& polearm);
items::Axe Filled(const items::Axe& axe);
items::Mace Filled(const items::Mace& mace);
items::Staff Filled(const items::Staff& staff);

/// The height of the mace's head or the staff's gem, with its collar.
float HeadHeight(const items::Mace& mace);
float HeadHeight(const items::Staff& staff);

/// What would break the weapon's mesh, such as a size below zero.
absl::Status CheckWeaponLook(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WEAPONS_H_
