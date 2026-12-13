#ifndef NANOMMO_COMMON_CONTENT_SKILLS_H_
#define NANOMMO_COMMON_CONTENT_SKILLS_H_

#include <cstdint>
#include <map>
#include <set>
#include <string_view>

#include "absl/status/statusor.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// The skills in the skills file, by id, the ones each new player knows, and
/// the swing on Space, which is one of them.
struct SkillTable {
  std::map<uint32_t, skills::Skill> by_id;
  std::set<uint32_t> starting;
  uint32_t attack = 0;
};

/// The skills in text format, or what's wrong, such as an unknown field, a
/// missing or shared id, no level, a landing after the end, keys going back in
/// time or past the end, or an unknown starting skill or follow-on swing.
absl::StatusOr<SkillTable> ParseSkills(std::string_view text);

/// How far from one key to the next the ease has got, `t` of the way there in
/// time, both from 0 to 1.
float Eased(skills::Ease ease, float t);

/// How far the skill's strides have taken the player, in metres, `ms` into
/// it: from none at its start, eased towards each stride in turn, and the
/// last's once it's done.
float AheadAt(const skills::Effect& effect, float ms);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SKILLS_H_
