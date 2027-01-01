#include "common/content/combat.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string_view>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

absl::StatusOr<combat::Combat> ParseCombat(std::string_view text) {
  combat::Combat rules;
  if (const absl::Status parsed = ParseText(text, rules); !parsed.ok()) {
    return parsed;
  }
  const combat::Critical& critical = rules.critical();
  if (critical.chance() > critical.most() || critical.most() > 100) {
    return absl::InvalidArgumentError(
        absl::StrCat("critical hits need chance <= most <= 100, and have ",
                     critical.chance(), " and ", critical.most()));
  }
  if (critical.damage() < 1.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat("a critical hit does ", critical.damage(),
                     " times the damage, which is less than a normal one"));
  }
  const combat::Miss& miss = rules.miss();
  if (miss.least() > miss.chance() || miss.chance() > miss.most() ||
      miss.most() + critical.most() > 100) {
    return absl::InvalidArgumentError(
        absl::StrCat("misses need least <= chance <= most, and have ",
                     miss.least(), ", ", miss.chance(), " and ", miss.most(),
                     ", which with the critical hits is at most 100"));
  }
  return rules;
}

float CriticalChance(const combat::Critical& rules, int added) {
  const int percent = std::clamp(static_cast<int>(rules.chance()) + added, 0,
                                 static_cast<int>(rules.most()));
  return static_cast<float>(percent) / 100.0f;
}

float MissChance(const combat::Miss& rules, int accuracy, int dodge) {
  const int percent = std::clamp(
      static_cast<int>(rules.chance()) + dodge - accuracy,
      static_cast<int>(rules.least()), static_cast<int>(rules.most()));
  return static_cast<float>(percent) / 100.0f;
}

int CriticalDamage(const combat::Critical& rules, int damage) {
  return std::max(damage, static_cast<int>(std::lround(
                              rules.damage() * static_cast<float>(damage))));
}

int Recovered(const combat::Recovery& rules, int most,
              std::chrono::nanoseconds before, std::chrono::nanoseconds now) {
  if (rules.full_s() == 0) {
    return 0;
  }
  const auto healed = [&](std::chrono::nanoseconds calm) {
    const int64_t seconds =
        std::chrono::floor<std::chrono::seconds>(calm).count() -
        static_cast<int64_t>(rules.after_s());
    return std::max<int64_t>(seconds, 0) * most /
           static_cast<int64_t>(rules.full_s());
  };
  return static_cast<int>(healed(now) - healed(before));
}

}  // namespace nanommo
