#ifndef NANOMMO_TOOLS_BOT_QUESTS_H_
#define NANOMMO_TOOLS_BOT_QUESTS_H_

#include <cstdint>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

struct Errand {
  enum class Kind { kHunt, kTake, kHear, kTurnIn, kSwear, kMarch, kGather };
  Kind kind = Kind::kHunt;
  float x = 0.0f;
  float z = 0.0f;
  uint32_t monster = 0;
  protocol::Quest quest;
  uint32_t herald = 0;
};

/// Meters. Range at which a living boss attracts bots.
inline constexpr float kJoinTheFight = 60.0f;

/// roll picks among the suitable monsters and people, to spread the bots.
std::optional<Errand> NextErrand(const Content& content,
                                 const protocol::Quests& quests,
                                 const protocol::World& seen, float x, float z,
                                 uint32_t roll = 0);

/// False if it's out of sight.
bool Dead(const protocol::World& seen, uint32_t monster);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_QUESTS_H_
