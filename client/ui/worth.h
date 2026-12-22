#ifndef NANOMMO_CLIENT_UI_WORTH_H_
#define NANOMMO_CLIENT_UI_WORTH_H_

#include <vector>

#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What a character does in a fight with what they wear, by the server's own
/// sums. What they drank isn't in it, which the client isn't told.
struct Worth {
  /// Of each swing of the chain on Space, or empty with bare hands.
  std::vector<int> swings;
  /// On average, for as long as they swing.
  float damage_a_second = 0.0f;
  /// In meters.
  float reach = 0.0f;
  /// Off each blow of a monster.
  int armour = 0;
  /// More than the level gives.
  int health = 0;
  /// In meters a second, on what they ride if they have a mount.
  float runs = 0.0f;
  bool rides = false;
};

Worth WorthOf(const ItemTable& items, const SkillTable& skills, int level,
              const protocol::Inventory& bag);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_WORTH_H_
