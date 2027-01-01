#include "client/ui/formulas.h"

#include <cmath>
#include <cstdlib>
#include <string>

#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/net/interpolation.h"
#include "common/content/combat.h"

namespace nanommo {

namespace {

// "+ 5" or "- 5".
std::string Signed(int number) {
  return absl::StrFormat("%c %d", number < 0 ? '-' : '+', std::abs(number));
}

int Percent(float chance) {
  return static_cast<int>(std::lround(100.0f * chance));
}

// Adds the limit that changed a sum.
std::string Limited(const std::string& sum, int before, int after) {
  if (before == after) {
    return sum;
  }
  return absl::Substitute(
      before > after ? Tr("$0, at most $1%") : Tr("$0, at least $1%"), sum,
      after);
}

std::string Damage(const combat::Critical& rules, const protocol::Event& blow) {
  const unsigned damage = blow.roll().damage();
  switch (blow.result()) {
    case protocol::HIT_MISSED:
      return absl::Substitute(Tr("$0 x 0 = 0, a miss"), damage);
    case protocol::HIT_CRITICAL:
      return absl::Substitute(Tr("round($0 x $1) = $2, a critical hit"), damage,
                              rules.damage(), blow.amount());
    default:
      return absl::Substitute(Tr("$0 x 1 = $0, a hit"), damage);
  }
}

}  // namespace

WorkedBlow WorkOut(const combat::Combat& rules, const protocol::Event& blow) {
  const protocol::Roll& roll = blow.roll();
  const combat::Miss& miss = rules.miss();
  const combat::Critical& critical = rules.critical();
  const int critical_sum =
      static_cast<int>(critical.chance()) + roll.critical();
  const int critical_chance =
      Percent(CriticalChance(critical, roll.critical()));
  int miss_chance = 0;
  WorkedBlow worked;
  if (roll.has_dodge()) {
    const int sum =
        static_cast<int>(miss.chance()) + roll.dodge() - roll.accuracy();
    miss_chance = Percent(MissChance(miss, roll.accuracy(), roll.dodge()));
    worked.miss = Limited(
        absl::Substitute(Tr("$0% $1% dodge $2% accuracy = $3%"), miss.chance(),
                         Signed(roll.dodge()), Signed(-roll.accuracy()), sum),
        sum, miss_chance);
  } else {
    worked.miss = Tr("0%, all blows hit a tower");
  }
  worked.critical = Limited(
      absl::Substitute(Tr("$0% $1% from items = $2%"), critical.chance(),
                       Signed(roll.critical()), critical_sum),
      critical_sum, critical_chance);
  worked.damage = Damage(critical, blow);
  const double extra = critical.damage() - 1.0;
  const double average = roll.damage() * (1.0 - miss_chance / 100.0 +
                                          extra * critical_chance / 100.0);
  worked.average = absl::StrFormat("%u x (1 - %.2f + %g x %.2f) = %g",
                                   roll.damage(), miss_chance / 100.0, extra,
                                   critical_chance / 100.0, average);
  return worked;
}

std::string WorkOutDelay(double wait) {
  const auto milliseconds = [](double seconds) {
    return static_cast<int>(std::lround(1000.0 * seconds));
  };
  const int measured = milliseconds(wait);
  const int spare = milliseconds(Interpolation::kSpare);
  const int least = milliseconds(Interpolation::kLeastDelay);
  const int most = milliseconds(Interpolation::kMostDelay);
  const int sum = measured + spare;
  std::string text = absl::StrFormat("%d + %d = %d", measured, spare, sum);
  if (sum < least) {
    text =
        absl::StrFormat("max(%d + %d, %d) = %d", measured, spare, least, least);
  } else if (sum > most) {
    text =
        absl::StrFormat("min(%d + %d, %d) = %d", measured, spare, most, most);
  }
  return absl::Substitute(Tr("$0 ms"), text);
}

}  // namespace nanommo
