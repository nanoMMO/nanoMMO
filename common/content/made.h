#ifndef NANOMMO_COMMON_CONTENT_MADE_H_
#define NANOMMO_COMMON_CONTENT_MADE_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

#include "absl/status/status.h"

#include "common/content/skills.pb.h"

namespace nanommo {

/// Bit layout of a made skill's id, by MadeId(). The id is the whole recipe,
/// which lets each client compose the skills of the players around it.
///
/// ```
///   bit 29   27..25    24..20  19..15  14..10   9..5    4..0
///   1        element   beat 5  beat 4  beat 3   beat 2  beat 1    0 for none
/// ```
inline constexpr uint32_t kMadeSkill = 1u << 29;

inline constexpr std::size_t kMostBeats = 5;

constexpr bool IsMade(uint32_t skill) { return skill >> 29 == 1; }

struct MadeRecipe {
  /// Beat ids in order.
  std::vector<uint32_t> beats;
  /// Part id of the element, or 0.
  uint32_t element = 0;
};

/// 0 for a recipe that doesn't fit, such as one of six beats.
uint32_t MadeId(const MadeRecipe& recipe);

/// nullopt for an id with a gap between the beats, or without beats.
std::optional<MadeRecipe> RecipeOf(uint32_t id);

/// What the beat before does for a beat.
enum class Carry : uint8_t { kNone, kAirborne, kMomentum, kAgain };

struct MadeStep {
  uint32_t beat = 0;
  /// Start in the skill.
  uint32_t from_ms = 0;
  Carry carry = Carry::kNone;
  uint32_t damage = 0;
};

struct Composed {
  skills::Skill skill;
  std::vector<MadeStep> steps;
};

absl::Status CheckBeat(const skills::Beat& beat);

/// Joins the beats of a recipe into one skill. Each goes on from the last key
/// of the one before, a cut from the left takes `back`, and the last blow is
/// the hardest. nullopt for a beat or an element that isn't there.
std::optional<Composed> Compose(const MadeRecipe& recipe,
                                const std::map<uint32_t, skills::Beat>& beats,
                                const std::map<uint32_t, skills::Part>& parts);

/// Composes made skills as they're asked for and keeps them. Thread-safe.
class MadeSkills {
 public:
  MadeSkills(std::map<uint32_t, skills::Beat> beats,
             std::map<uint32_t, skills::Part> parts);

  /// nullptr for an id that isn't a recipe of these beats. The skill stays
  /// valid as long as this object.
  const skills::Skill* Find(uint32_t id) const;
  /// The steps of the same skill, for the page that makes it.
  const Composed* Look(uint32_t id) const;

  const std::map<uint32_t, skills::Beat>& beats() const { return beats_; }

 private:
  const std::map<uint32_t, skills::Beat> beats_;
  const std::map<uint32_t, skills::Part> parts_;
  mutable std::mutex mutex_;
  mutable std::map<uint32_t, Composed> made_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_MADE_H_
