#ifndef NANOMMO_TOOLS_BOT_BOUT_H_
#define NANOMMO_TOOLS_BOT_BOUT_H_

#include <cstdint>
#include <map>
#include <random>
#include <span>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/place.h"

namespace nanommo {

/// What a bot goes by in a fight.
struct Bout {
  Place here;
  Place foe;
  /// Meters from the middle of the foe to the edge.
  float girth = 0.0f;
  int health = 0;
  int max_health = 0;
  skills::Skill::Grip grip = skills::Skill::ANY;

  /// Meters to the edge of the foe.
  float Away() const;
};

/// Skill to use now, one of those `known` that fit the grip, or 0. A skill that
/// heals waits for a wound, and one that hits all around for the foe to be in
/// reach.
/// `cooldowns` are in milliseconds by skill, as in World.cooldowns.
uint32_t ChooseSkill(const Content& content, std::span<const uint32_t> known,
                     const std::map<uint32_t, uint32_t>& cooldowns,
                     const Bout& bout, std::mt19937& random);

/// Meters.
inline constexpr float kArmsLength = 1.6f;

/// Keys of a run around the foe, one way for a `turn` of 1 and the other way
/// for -1. They lead back to about kArmsLength from the foe's edge.
protocol::Input StepAround(const Bout& bout, float turn);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BOUT_H_
