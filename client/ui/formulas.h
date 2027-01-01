#ifndef NANOMMO_CLIENT_UI_FORMULAS_H_
#define NANOMMO_CLIENT_UI_FORMULAS_H_

#include <string>

#include "common/content/combat.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Formulas with their numbers filled in, translated, for Stats for nerds.

/// The sums behind a blow, as in docs/combat.md.
struct WorkedBlow {
  std::string miss;
  std::string critical;
  std::string damage;
  /// Expected damage over many blows with the same numbers.
  std::string average;
};

/// `blow` is an EVENT_HIT with a roll.
WorkedBlow WorkOut(const combat::Combat& rules, const protocol::Event& blow);

/// The interpolation delay that `wait` leads to, as in Interpolation::Wanted().
/// Seconds.
std::string WorkOutDelay(double wait);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_FORMULAS_H_
