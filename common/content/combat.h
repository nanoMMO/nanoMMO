#ifndef NANOMMO_COMMON_CONTENT_COMBAT_H_
#define NANOMMO_COMMON_CONTENT_COMBAT_H_

#include <chrono>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/combat.pb.h"

namespace nanommo {

absl::StatusOr<combat::Combat> ParseCombat(std::string_view text);

/// Chance that a blow is critical, [0, 1]. `added` is STAT_CRITICAL of the
/// attacker, in percentage points.
float CriticalChance(const combat::Critical& rules, int added);

/// Chance that a blow misses, [0, 1]. `accuracy` is STAT_ACCURACY of the
/// attacker and `dodge` STAT_DODGE of the target, in percentage points.
float MissChance(const combat::Miss& rules, int accuracy, int dodge);

/// Rounded, at least `damage`.
int CriticalDamage(const combat::Critical& rules, int damage);

/// Health that comes back between two times without a fight, of `most` in all.
/// Changes once a second.
int Recovered(const combat::Recovery& rules, int most,
              std::chrono::nanoseconds before, std::chrono::nanoseconds now);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_COMBAT_H_
