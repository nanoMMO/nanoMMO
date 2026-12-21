#ifndef NANOMMO_COMMON_CONTENT_SKILLS_H_
#define NANOMMO_COMMON_CONTENT_SKILLS_H_

#include <cstdint>
#include <map>
#include <set>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/skills.pb.h"

namespace nanommo {

/// A designed skill's id is this with its parts' ids under it, a byte each.
inline constexpr uint32_t kDesigned = 1u << 24;

/// Set in an emote's id where skills go, such as on the hotbar.
inline constexpr uint32_t kEmoteSkill = 1u << 30;

constexpr uint32_t EmoteSkill(uint32_t emote) { return kEmoteSkill | emote; }

/// The emote's id, or 0 for a skill's.
constexpr uint32_t EmoteOf(uint32_t skill) {
  return (skill & kEmoteSkill) != 0 ? skill & ~kEmoteSkill : 0;
}

constexpr uint32_t DesignedId(uint32_t shape, uint32_t element,
                              uint32_t modifier) {
  return kDesigned | shape << 16 | element << 8 | modifier;
}

/// The skills by id, and the ones designed from parts by their designed ids.
struct SkillTable {
  std::map<uint32_t, skills::Skill> by_id;
  std::set<uint32_t> starting;
  uint32_t attack = 0;
  std::map<uint32_t, skills::Part> parts;
  std::map<uint32_t, skills::Skill> designs;
  /// The poses of fishing, which the hotbar leaves out.
  skills::Fishing fishing;
};

absl::StatusOr<SkillTable> ParseSkills(std::string_view text);

absl::StatusOr<std::map<uint32_t, skills::Emote>> ParseEmotes(
    std::string_view text);

/// Whether it hurts the one foe picked, where others hit all round or heal.
inline bool NeedsTarget(const skills::Effect& effect) {
  return (effect.weapon() || effect.damage() > 0) && !effect.all();
}

/// A skill from the file or a designed one, or nullptr.
const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id);

/// With `t` and the result from 0 to 1.
float Eased(skills::Ease ease, float t);

/// How far the strides have taken the player, in meters, `ms` into the skill.
float AheadAt(const skills::Effect& effect, float ms);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKILLS_H_
