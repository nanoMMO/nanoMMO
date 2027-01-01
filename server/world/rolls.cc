#include "server/world/rolls.h"

#include <cstdint>
#include <optional>
#include <random>
#include <utility>

namespace nanommo {

RolledBlow RollBlow(const combat::Combat& rules, const Stats& striker,
                    std::optional<int> dodge, int damage,
                    std::mt19937& random) {
  const float misses =
      dodge ? MissChance(rules.miss(), striker.accuracy, *dodge) : 0.0f;
  const float critical = CriticalChance(rules.critical(), striker.critical);
  protocol::Roll with;
  with.set_accuracy(striker.accuracy);
  with.set_critical(striker.critical);
  if (dodge) {
    with.set_dodge(*dodge);
  }
  with.set_damage(static_cast<uint32_t>(damage));
  RolledBlow blow{.damage = damage, .roll = std::move(with)};
  if (misses + critical <= 0.0f) {
    return blow;
  }
  const float roll = std::uniform_real_distribution<float>()(random);
  if (roll < misses) {
    blow.damage = 0;
    blow.result = protocol::HIT_MISSED;
  } else if (roll < misses + critical) {
    blow.damage = CriticalDamage(rules.critical(), damage);
    blow.result = protocol::HIT_CRITICAL;
  }
  return blow;
}

bool RollMiss(const combat::Miss& rules, int accuracy, int dodge,
              std::mt19937& random) {
  const float chance = MissChance(rules, accuracy, dodge);
  return chance > 0.0f && std::bernoulli_distribution(chance)(random);
}

}  // namespace nanommo
