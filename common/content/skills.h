#ifndef NANOMMO_COMMON_CONTENT_SKILLS_H_
#define NANOMMO_COMMON_CONTENT_SKILLS_H_

#include <cstdint>
#include <map>
#include <set>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/skills.pb.h"

namespace nanommo {

/// A designed skill's id holds its parts' ids, a byte each, above the ids of
/// the skills in the file.
inline constexpr uint32_t kDesigned = 1u << 24;

/// An emote's id where skills go, on the hotbar and in the skills window,
/// above the designed skills' ids, with the emote's id under it.
inline constexpr uint32_t kEmoteSkill = 1u << 30;

constexpr uint32_t EmoteSkill(uint32_t emote) { return kEmoteSkill | emote; }

/// The emote of an id where skills go, or 0 for a skill's.
constexpr uint32_t EmoteOf(uint32_t skill) {
  return (skill & kEmoteSkill) != 0 ? skill & ~kEmoteSkill : 0;
}

constexpr uint32_t DesignedId(uint32_t shape, uint32_t element,
                              uint32_t modifier) {
  return kDesigned | shape << 16 | element << 8 | modifier;
}

/// The skills in the skills file, by id, the ones each new player knows, and
/// the swing on Space, which is one of them. And the parts players design
/// skills from, by id, with the skills they make, by their designed ids, one
/// per shape, element and modifier or none. A designed skill's cooldown,
/// damage, reach, burn and chill are what its parts add up to, multiplied by
/// the parts' times, and its look is the shape's, in the element's colour,
/// with the element's fx from the hit on.
struct SkillTable {
  std::map<uint32_t, skills::Skill> by_id;
  std::set<uint32_t> starting;
  uint32_t attack = 0;
  std::map<uint32_t, skills::Part> parts;
  std::map<uint32_t, skills::Skill> designs;
  /// The skills whose moves a player fishing takes, which the hotbar leaves
  /// out.
  skills::Fishing fishing;
};

/// The skills in text format, or what's wrong, such as an unknown field, a
/// missing or shared id, no level, a landing after the end, keys going back in
/// time or past the end, a glyph whose letter isn't in the table of glyphs, an
/// unknown starting skill or follow-on swing, an element that isn't an
/// element's part, or a part's id past 255.
absl::StatusOr<SkillTable> ParseSkills(std::string_view text);

/// The emotes in text format, by id, or what's wrong, such as an unknown
/// field, a missing or shared id or name, an emote without a sentence, or a
/// move without keys or with keys going back in time.
absl::StatusOr<std::map<uint32_t, skills::Emote>> ParseEmotes(
    std::string_view text);

/// Whether a skill with this effect hurts the one foe picked, as a swing of
/// the weapon does, which needs one picked to use it. A skill that hurts all
/// round the player, or heals, goes without.
inline bool NeedsTarget(const skills::Effect& effect) {
  return (effect.weapon() || effect.damage() > 0) && !effect.all();
}

/// A skill in the file, or a designed one, by its id, or nullptr.
const skills::Skill* FindSkill(const SkillTable& skills, uint32_t id);

/// How far from one key to the next the ease has got, `t` of the way there in
/// time, both from 0 to 1.
float Eased(skills::Ease ease, float t);

/// How far the skill's strides have taken the player, in metres, `ms` into
/// it: from none at its start, eased towards each stride in turn, and the
/// last's once it's done.
float AheadAt(const skills::Effect& effect, float ms);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKILLS_H_
