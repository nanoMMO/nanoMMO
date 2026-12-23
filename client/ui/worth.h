#ifndef NANOMMO_CLIENT_UI_WORTH_H_
#define NANOMMO_CLIENT_UI_WORTH_H_

#include <vector>

#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Combat stats from level and equipment, with the server's formulas. Excludes
/// potion effects, which the server doesn't send.
struct Worth {
  /// Damage of each hit in the attack chain. Empty without a weapon.
  std::vector<int> swings;
  /// Average over the attack chain.
  float damage_a_second = 0.0f;
  /// Meters.
  float reach = 0.0f;
  /// Damage reduction per monster hit.
  int armor = 0;
  /// Bonus on top of the level's health.
  int health = 0;
  /// m/s, with the mount if there is one.
  float runs = 0.0f;
  bool rides = false;
};

Worth WorthOf(const ItemTable& items, const SkillTable& skills, int level,
              const protocol::Inventory& bag);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_WORTH_H_
