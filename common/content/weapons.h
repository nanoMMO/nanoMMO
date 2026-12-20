#ifndef NANOMMO_COMMON_CONTENT_WEAPONS_H_
#define NANOMMO_COMMON_CONTENT_WEAPONS_H_

#include "absl/status/status.h"

#include "common/content/items.pb.h"

namespace nanommo {

/// The weapon's look with each part it leaves out set to what a plain one
/// has, which the client forges it from and the checks go by. A polearm's
/// head and a mace's head pick their own sizes.
items::Polearm Filled(const items::Polearm& polearm);
items::Axe Filled(const items::Axe& axe);
items::Mace Filled(const items::Mace& mace);
items::Staff Filled(const items::Staff& staff);

/// How tall a filled mace's head stands, from where it meets the haft to its
/// top, and a filled staff's gem, with the prongs' collar under it.
float HeadHeight(const items::Mace& mace);
float HeadHeight(const items::Staff& staff);

/// What's wrong with a look's sword, polearm, axe, mace or staff that would
/// break its mesh, such as a size below zero, more spikes than a head can
/// take, or a head longer than the whole of it.
absl::Status CheckWeaponLook(const items::Look& look);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WEAPONS_H_
