#ifndef NANOMMO_SERVER_WORLD_ROLLS_H_
#define NANOMMO_SERVER_WORLD_ROLLS_H_

#include <optional>
#include <random>

#include "common/content/combat.h"
#include "common/protocol/nanommo.pb.h"
#include "server/world/units.h"

namespace nanommo {

/// What a blow does to one target.
struct RolledBlow {
  int damage = 0;
  protocol::HitResult result = protocol::HIT_NORMAL;
  /// nullopt for damage that isn't rolled, such as a burn.
  std::optional<protocol::Roll> roll;
};

/// One roll of a player's blow decides between a miss, a critical hit and a
/// normal one. `dodge` is nullopt for a target that all blows hit. `random`
/// stays as it is at a chance of 0, here and below.
RolledBlow RollBlow(const combat::Combat& rules, const Stats& striker,
                    std::optional<int> dodge, int damage, std::mt19937& random);

/// Rolls whether the plain blow of a monster misses.
bool RollMiss(const combat::Miss& rules, int accuracy, int dodge,
              std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_ROLLS_H_
