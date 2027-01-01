#ifndef NANOMMO_CLIENT_FIGURES_BLOWS_H_
#define NANOMMO_CLIENT_FIGURES_BLOWS_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/items.h"
#include "common/content/skills.h"

namespace nanommo {

/// Hit of a skill.
struct Beat {
  /// Seconds from the start of the cast.
  float at = 0.0f;
  /// Factor on the stop_ms of the skill.
  float weight = 1.0f;
};

/// Hits in order of time. Weapon skills use the hit_ms of the weapon. `weapon`
/// is nullptr for bare hands.
std::vector<Beat> BeatsOf(const skills::Skill& skill,
                          const items::Weapon* weapon);

/// Ids of the monsters in reach, predicted on the client from the drawn
/// positions. The server decides on the damage. Includes monsters that died
/// within the last 0.2 s, since the death may arrive before the hit frame.
/// `beat` picks the blow, which can have a separate reach, and the target of a
/// skill that hops.
std::vector<uint32_t> StruckBy(const skills::Skill& skill,
                               const items::Weapon* weapon,
                               const Figure& attacker,
                               const std::vector<Figure>& figures,
                               int beat = 0);

/// Monster that a beat of a skill with Effect.hops goes to, by HopAt().
/// Predicted as in StruckBy().
std::optional<uint32_t> HopOf(const skills::Skill& skill,
                              const Figure& attacker,
                              const std::vector<Figure>& figures, int beat);

/// Ids of the players in reach, who are the target of a duel or war and, with
/// `battle`, those of other factions that an area covers.
std::vector<uint32_t> RivalsStruckBy(const skills::Skill& skill,
                                     const items::Weapon* weapon,
                                     const Figure& attacker,
                                     const std::vector<Figure>& figures,
                                     int beat, bool battle);

/// Hit frame of a player. Hit stop and impact sound both start on it.
struct Contact {
  /// Id of the attacker.
  uint32_t player = 0;
  uint32_t skill = 0;
  uint32_t weapon = 0;
  /// Index and number of the hits of the skill.
  int beat = 0;
  int beats = 1;
  /// Beat.weight.
  float weight = 1.0f;
  /// Monster ids, and player ids from RivalsStruckBy(). Both are empty on a
  /// miss.
  std::vector<uint32_t> struck;
  std::vector<uint32_t> rivals;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BLOWS_H_
