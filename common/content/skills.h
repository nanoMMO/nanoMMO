#ifndef NANOMMO_COMMON_CONTENT_SKILLS_H_
#define NANOMMO_COMMON_CONTENT_SKILLS_H_

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/made.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// Bit layout of a designed skill's id, by DesignedId().
///
/// ```
///   bit 24   23..16   15..8     7..0
///   1        shape    element   modifier     ids of Parts, 0 for no modifier
/// ```
inline constexpr uint32_t kDesigned = 1u << 24;

constexpr bool IsDesigned(uint32_t skill) { return skill >> 24 == 1; }

/// Marks an emote where skill ids are expected, such as in the hotbar.
inline constexpr uint32_t kEmoteSkill = 1u << 30;

constexpr uint32_t EmoteSkill(uint32_t emote) { return kEmoteSkill | emote; }

/// The emote's id, or 0 for a skill.
constexpr uint32_t EmoteOf(uint32_t skill) {
  return (skill & kEmoteSkill) != 0 ? skill & ~kEmoteSkill : 0;
}

constexpr uint32_t DesignedId(uint32_t shape, uint32_t element,
                              uint32_t modifier) {
  return kDesigned | shape << 16 | element << 8 | modifier;
}

/// Skills by id. `designs` has a skill for each combination of parts.
struct SkillTable {
  std::map<uint32_t, skills::Skill> by_id;
  std::set<uint32_t> starting;
  /// Ids by those they replace, from Skill.replaces.
  std::map<uint32_t, uint32_t> replaced;
  uint32_t attack = 0;
  /// Of a skill without its own.
  float push_chance = 1.0f;
  std::map<uint32_t, skills::Part> parts;
  std::map<uint32_t, skills::Skill> designs;
  /// Animations of fishing. They don't go in the hotbar.
  skills::Fishing fishing;
  skills::Celebration new_level;
  skills::Celebration quest_done;
  /// Null in tables made by hand.
  std::shared_ptr<const MadeSkills> made;
};

absl::StatusOr<SkillTable> ParseSkills(std::string_view text);

/// Whether an art is dust or stones without a color and shades, which take the
/// colors of the ground where they rise.
bool TakesLand(const skills::Fx& art);

absl::StatusOr<std::map<uint32_t, skills::Emote>> ParseEmotes(
    std::string_view text);

/// Single-target damage. Area skills and heals need no target.
inline bool NeedsTarget(const skills::Effect& effect) {
  return (effect.weapon() || effect.damage() > 0) && !effect.all();
}

/// Stays on the last key, such as sitting. A jump ends it first.
inline bool Sits(const std::map<uint32_t, skills::Emote>& emotes,
                 uint32_t emote) {
  const auto found = emotes.find(emote);
  return found != emotes.end() && found->second.ending() == skills::Emote::HOLD;
}

/// On a bench, a chair or a throne.
inline bool SitsOnSeat(const std::map<uint32_t, skills::Emote>& emotes,
                       uint32_t emote) {
  const auto found = emotes.find(emote);
  return found != emotes.end() &&
         found->second.seated() != skills::Emote::NOWHERE;
}

/// The pose on a seat of that kind, or 0 without one in the content.
uint32_t SeatedEmote(const std::map<uint32_t, skills::Emote>& emotes,
                     skills::Emote::Seated seated);

/// Looks in by_id and designs, and composes a made skill. nullptr if unknown.
const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id);

/// Writes out the repeats of the keys and of the places. False for a repeat of
/// more entries than there are before it.
bool Unroll(skills::Move& move);

/// t is in [0, 1], and so is the result except with SETTLE, which peaks at 1.1.
float Eased(skills::Ease ease, float t);

/// Target of a blow with Effect.hops. `near` has the ids in reach, ascending.
/// Starts at `first`, or at the lowest id if it's not in reach.
///
/// ```
///   near {2, 5, 9}, first 5    blow  0  1  2  3  4
///                              id    5  9  2  5  9
/// ```
std::optional<uint32_t> HopAt(const std::vector<uint32_t>& near, uint32_t first,
                              int blow);

/// Meters the skill's strides have moved the player forward after `ms`.
float AheadAt(const skills::Effect& effect, float ms);

/// The effect with the reach and the area of one of its blows, which the beats
/// of a made skill have. `index` is in the order of the blows.
skills::Effect EffectAt(const skills::Effect& effect, int index);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKILLS_H_
