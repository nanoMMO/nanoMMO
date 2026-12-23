#ifndef NANOMMO_COMMON_CONTENT_SKILLS_H_
#define NANOMMO_COMMON_CONTENT_SKILLS_H_

#include <cstdint>
#include <map>
#include <set>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/skills.pb.h"

namespace nanommo {

/// Bit layout of a designed skill's id, by DesignedId().
///
/// ```
///   bit 24   23..16   15..8     7..0
///   1        shape    element   modifier     ids of Parts, 0 for no modifier
/// ```
inline constexpr uint32_t kDesigned = 1u << 24;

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
  uint32_t attack = 0;
  std::map<uint32_t, skills::Part> parts;
  std::map<uint32_t, skills::Skill> designs;
  /// Animations of fishing. They don't go in the hotbar.
  skills::Fishing fishing;
};

absl::StatusOr<SkillTable> ParseSkills(std::string_view text);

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

/// Looks in by_id and designs. nullptr if unknown.
const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id);

/// Writes out the repeats of the keys and of the places. False for a repeat of
/// more entries than there are before it.
bool Unroll(skills::Move& move);

/// t is in [0, 1], and so is the result except with SETTLE, which peaks at 1.1.
float Eased(skills::Ease ease, float t);

/// Meters the skill's strides have moved the player forward after `ms`.
float AheadAt(const skills::Effect& effect, float ms);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKILLS_H_
